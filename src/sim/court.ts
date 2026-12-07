import { BUILDINGS } from '../data/buildings';
import { COURT, JOBS, MINISTRIES, type JobKind } from '../data/court';
import { DYNASTY } from '../data/dynasty';
import { SKILLS, type SkillId } from '../data/traits';
import type { ActionResult } from './actions';
import { yearlyDeathChance } from './dynasty';
import { ageOf, charById, chronicle, effectiveSkills, fullName, livingFamily } from './family';
import { makePerson } from './people';
import { opinion, shiftOpinion } from './relations';
import { aggression, cunning } from './temper';
import type { Character, GameState, PendingEvent, Post } from './state';

/**
 * The court: people a house sets to work for it. Family members serve for
 * nothing; colony notables, looking for a place, ask a wage and may walk out
 * if poorly paid or poorly led. Ministers run an area in place of the head,
 * directors run a building, governors an outpost, envoys sit at another
 * faction's court and spies hide in it.
 */

const fail = (error: string): ActionResult => ({ ok: false, error });

/** Whether a faction keeps a court: houses do. */
export function hasCourt(state: GameState, fid: string): boolean {
  const f = state.factions[fid];
  return !!f && f.kind === 'house' && !f.gone;
}

/** The living people holding posts at a faction's court. */
export function courtiers(state: GameState, fid: string): Character[] {
  const f = state.factions[fid];
  if (!f) return [];
  const out: Character[] = [];
  for (const id of f.court ?? []) {
    const c = charById(state, id);
    if (c && c.died === null && c.employer === fid && c.post) out.push(c);
  }
  return out;
}

/** Colony notables looking for a place at court. */
export function seekers(state: GameState): Character[] {
  return state.characters.filter((c) => c.seeking !== undefined && c.died === null && !c.employer);
}

const isFamily = (c: Character, fid: string) => c.household === fid;

/** The skill a post calls for. */
export function postSkill(post: Post): SkillId {
  return post.kind === 'minister' ? post.area! : (JOBS[post.kind].skill ?? 'diplomacy');
}

/** How good someone is at a post. */
export function skillAt(c: Character, post: Post): number {
  return effectiveSkills(c)[postSkill(post)];
}

/** What a notable asks a season: more for a stronger best skill. */
export function fairWage(c: Character): number {
  const best = Math.max(...Object.values(effectiveSkills(c)));
  return Math.round(COURT.wageBase + COURT.wagePerSkill * best);
}

/** What a courtier is paid a season: nothing for family. */
export function wageOf(c: Character, fid: string): number {
  return isFamily(c, fid) ? 0 : (c.wage ?? fairWage(c));
}

/** A faction's wage bill a season. */
export function wageBill(state: GameState, fid: string): number {
  return courtiers(state, fid).reduce((n, c) => n + wageOf(c, fid), 0);
}

/** A post in words: "Minister of the treasury", "Spy in House Okafor". */
export function postName(state: GameState, post: Post): string {
  switch (post.kind) {
    case 'minister':
      return `Minister of ${MINISTRIES[post.area!]}`;
    case 'director':
    case 'governor':
      return `${JOBS[post.kind].name} of the ${BUILDINGS[state.tiles[post.index!]?.building ?? 'outpost']?.name.toLowerCase() ?? 'building'}`;
    case 'envoy':
      return `Envoy to ${state.factions[post.target!]?.name ?? 'a lost house'}`;
    case 'spy':
      return `Spy in ${state.factions[post.target!]?.name ?? 'a lost house'}`;
  }
}

const samePost = (a: Post, b: Post) => a.kind === b.kind && a.area === b.area && a.index === b.index && a.target === b.target;

/** Who holds a post at a faction's court. */
export function holderOf(state: GameState, fid: string, post: Post): Character | undefined {
  return courtiers(state, fid).find((c) => samePost(c.post!, post));
}

/** Why a post is not one a faction can fill, or null. */
export function postBlock(state: GameState, fid: string, post: Post): string | null {
  switch (post.kind) {
    case 'minister':
      return post.area && SKILLS.some((s) => s.id === post.area) ? null : 'No such ministry';
    case 'director': {
      const t = state.tiles[post.index ?? -1];
      if (!t || t.owner !== fid || !t.building) return 'Not one of your buildings';
      if (t.building === 'outpost' || t.building === 'hall') return 'Halls and outposts take a governor';
      return null;
    }
    case 'governor': {
      const t = state.tiles[post.index ?? -1];
      return t && t.owner === fid && t.building === 'outpost' ? null : 'Not one of your outposts';
    }
    case 'envoy':
    case 'spy': {
      const f = state.factions[post.target ?? ''];
      if (!f || f.gone || f.id === fid) return 'No such faction';
      if (f.kind !== 'house') return 'They keep no court to send anyone to';
      return null;
    }
  }
}

/** The posts a faction could fill now, open or held. */
export function allPosts(state: GameState, fid: string): Post[] {
  const out: Post[] = SKILLS.map((s) => ({ kind: 'minister' as const, area: s.id }));
  state.tiles.forEach((t, i) => {
    if (t.owner !== fid || !t.building) return;
    if (t.building === 'outpost') out.push({ kind: 'governor', index: i });
    else if (t.building !== 'hall' && t.building !== 'habitat') out.push({ kind: 'director', index: i });
  });
  for (const f of Object.values(state.factions)) {
    if (f.id === fid || f.gone || f.kind !== 'house') continue;
    out.push({ kind: 'envoy', target: f.id }, { kind: 'spy', target: f.id });
  }
  return out;
}

/** Posts no one holds yet. */
export function openPosts(state: GameState, fid: string): Post[] {
  const held = courtiers(state, fid).map((c) => c.post!);
  return allPosts(state, fid).filter((p) => !held.some((h) => samePost(h, p)));
}

/** Family members free to serve: grown, not the head, not leading the army, holding no post. */
export function freeFamily(state: GameState, fid: string): Character[] {
  const f = state.factions[fid];
  return livingFamily(state, fid).filter(
    (c) => c.id !== f.headId && c.id !== f.army.commanderId && !c.post && ageOf(c, state.turn) >= DYNASTY.adultAge,
  );
}

/** Everyone a faction could appoint: its free family, then the notables seeking a place. */
export function candidates(state: GameState, fid: string): Character[] {
  return [...freeFamily(state, fid), ...seekers(state)];
}

/** Why a faction can't give this person this post, or null. */
export function canAppoint(state: GameState, fid: string, charId: number, post: Post): string | null {
  if (!hasCourt(state, fid)) return 'No court to appoint to';
  const c = charById(state, charId);
  if (!c || c.died !== null) return 'No one by that name';
  const block = postBlock(state, fid, post);
  if (block) return block;
  const mine = c.employer === fid && !!c.post;
  if (!mine && !candidates(state, fid).includes(c)) return c.employer ? `Serves ${state.factions[c.employer]?.name ?? 'another house'}` : 'Not free to serve';
  const holder = holderOf(state, fid, post);
  if (holder && holder.id !== c.id) return `${holder.name} holds that post`;
  if (holder?.id === c.id) return 'Already holds that post';
  if (!mine && !isFamily(c, fid) && state.factions[fid].credits < fairWage(c)) return `Asks ${fairWage(c)} credits a season, you have ${state.factions[fid].credits}`;
  return null;
}

/** Gives someone a post, on a state that is already the caller's to change. */
export function appointIn(state: GameState, fid: string, c: Character, post: Post) {
  const f = state.factions[fid];
  if (c.employer !== fid) {
    c.employer = fid;
    c.seeking = undefined;
    if (!isFamily(c, fid)) {
      c.wage = fairWage(c);
      c.loyalty = COURT.loyaltyStart;
    }
  }
  c.post = { ...post };
  f.court = [...(f.court ?? []).filter((id) => id !== c.id), c.id];
}

/** Lets someone go: family step down, notables go back to looking for a place. */
export function releaseIn(state: GameState, c: Character) {
  const f = c.employer ? state.factions[c.employer] : undefined;
  if (f) f.court = (f.court ?? []).filter((id) => id !== c.id);
  const family = !!c.employer && isFamily(c, c.employer);
  c.post = undefined;
  c.employer = undefined;
  c.wage = undefined;
  c.loyalty = undefined;
  if (!family && c.died === null && c.household === null) c.seeking = state.turn;
}

/** The player appoints someone, or moves a courtier to another post. */
export function appoint(state: GameState, charId: number, post: Post): ActionResult {
  const error = canAppoint(state, state.playerId, charId, post);
  if (error) return fail(error);
  const next = structuredClone(state);
  appointIn(next, next.playerId, charById(next, charId)!, post);
  return { ok: true, state: next };
}

/** The player lets a courtier go. */
export function dismiss(state: GameState, charId: number): ActionResult {
  const c = charById(state, charId);
  if (!c || c.employer !== state.playerId) return fail('Not at your court');
  const next = structuredClone(state);
  releaseIn(next, charById(next, charId)!);
  return { ok: true, state: next };
}

// ---------- What the court does ----------

/** A faction's minister for an area. */
export function ministerOf(state: GameState, fid: string, area: SkillId): Character | undefined {
  return courtiers(state, fid).find((c) => c.post!.kind === 'minister' && c.post!.area === area);
}

/**
 * The house's skills with its ministers: where a minister serves, the area
 * runs on the minister's skill plus a share of the head's, if that is better.
 */
export function withMinisters(state: GameState, fid: string, skills: Record<SkillId, number>): Record<SkillId, number> {
  for (const c of courtiers(state, fid)) {
    if (c.post!.kind !== 'minister') continue;
    const area = c.post!.area!;
    const run = Math.min(DYNASTY.maxSkill, effectiveSkills(c)[area] + Math.floor(skills[area] * COURT.headShare));
    skills[area] = Math.max(skills[area], run);
  }
  return skills;
}

/** The director running a building, if any. */
export function directorAt(state: GameState, index: number): Character | undefined {
  const owner = state.tiles[index]?.owner;
  if (!owner || !state.factions[owner]?.court?.length) return undefined;
  return courtiers(state, owner).find((c) => c.post!.kind === 'director' && c.post!.index === index);
}

/** A director's share of extra output. */
export function directorBoost(c: Character): number {
  return effectiveSkills(c).industry * COURT.directorPerIndustry;
}

/** Outposts with a governor. */
export function governed(state: GameState, fid: string): number[] {
  if (!state.factions[fid]?.court?.length) return [];
  return courtiers(state, fid).flatMap((c) => (c.post!.kind === 'governor' && state.tiles[c.post!.index!]?.owner === fid ? [c.post!.index!] : []));
}

/** Influence a season from governors. */
export function governorInfluence(state: GameState, fid: string): number {
  return courtiers(state, fid)
    .filter((c) => c.post!.kind === 'governor')
    .reduce((n, c) => n + Math.max(1, Math.floor(effectiveSkills(c).diplomacy / COURT.governorInfluencePer)), 0);
}

/** A faction's envoy or spy at another's court. */
export function agentIn(state: GameState, fid: string, kind: 'envoy' | 'spy', target: string): Character | undefined {
  if (!state.factions[fid]?.court?.length) return undefined;
  return courtiers(state, fid).find((c) => c.post!.kind === kind && c.post!.target === target);
}

/** The seats a faction's spies see around. */
export function spiedSeats(state: GameState, fid: string): number[] {
  if (!state.factions[fid]?.court?.length) return [];
  return courtiers(state, fid).flatMap((c) => {
    if (c.post!.kind !== 'spy') return [];
    const seat = state.factions[c.post!.target!]?.capital ?? -1;
    return seat >= 0 ? [seat] : [];
  });
}

/** The intrigue of a faction's minister of intelligence, guarding it against spies and plots. */
export function counterIntrigue(state: GameState, fid: string): number {
  const m = ministerOf(state, fid, 'intrigue');
  return m ? effectiveSkills(m).intrigue : 0;
}

/** Scheme odds added by a spy in the target's court, less what its minister of intelligence foils. */
export function spySchemeBonus(state: GameState, fid: string, target: string): number {
  const spy = agentIn(state, fid, 'spy', target);
  return (spy ? effectiveSkills(spy).intrigue * COURT.spySchemePerIntrigue : 0) - counterIntrigue(state, target) * COURT.counterScheme;
}

/** A spy's chance of being caught this season. */
export function caughtChance(state: GameState, spy: Character): number {
  const target = spy.post!.target!;
  const p = COURT.spyCaught - effectiveSkills(spy).intrigue * COURT.spyCaughtPerIntrigue + cunning(state, target) * COURT.spyCaughtCunning + counterIntrigue(state, target) * COURT.counterCaught;
  return Math.max(COURT.spyCaughtMin, p);
}

/** Army strength from a minister of war (the commander's skill counts on its own). */
export function warMinisterBonus(state: GameState, fid: string): number {
  const m = ministerOf(state, fid, 'war');
  return m ? effectiveSkills(m).war * COURT.warPerPoint : 0;
}

// ---------- Loyalty ----------

/** Where a courtier's loyalty is heading: their nature, the head's manner and their pay. */
export function loyaltyTarget(state: GameState, c: Character, fid: string, unpaid = false): number {
  let t = COURT.loyaltyBase;
  for (const tr of c.traits) t += COURT.loyaltyTraits[tr] ?? 0;
  const head = charById(state, state.factions[fid]?.headId ?? null);
  if (head) {
    t += (effectiveSkills(head).diplomacy - 5) * COURT.loyaltyPerDiplomacy;
    for (const tr of head.traits) t += COURT.headTraits[tr] ?? 0;
  }
  const fair = fairWage(c);
  t += ((wageOf(c, fid) - fair) / fair) * 50;
  if (unpaid) t += COURT.unpaid;
  return Math.max(0, Math.min(100, t));
}

/** A loyalty in words. */
export function loyaltyWord(n: number | undefined): string {
  if (n === undefined) return 'family';
  if (n >= 75) return 'devoted';
  if (n >= 55) return 'loyal';
  if (n >= 40) return 'restless';
  if (n >= COURT.quitBelow) return 'disloyal';
  return 'about to leave';
}

function raiseCard(state: GameState, c: Character) {
  const wage = wageOf(c, state.playerId);
  const asked = Math.max(wage + 2, Math.round(wage * (1 + COURT.raiseShare)));
  const card: PendingEvent = {
    id: state.nextEventId++,
    defId: 'raise',
    title: `${c.name} wants more`,
    text: `${fullName(state, c)}, your ${postName(state, c.post!).toLowerCase()}, asks for ${asked} credits a season instead of ${wage}. Refuse, and they will remember it.`,
    subjectId: c.id,
    choices: [
      { label: `Pay ${asked} a season`, effects: [{ kind: 'courtier', who: c.id, wage: asked, loyalty: COURT.raiseLoyalty }] },
      { label: 'Refuse', effects: [{ kind: 'courtier', who: c.id, loyalty: COURT.refuseLoyalty }] },
      { label: 'Let them go', effects: [{ kind: 'courtier', who: c.id, dismiss: true }] },
    ],
  };
  state.events.push(card);
}

// ---------- The season ----------

/** Drops posts that no longer make sense: a building lost, a target gone, a family member who now leads. */
function checkPosts(state: GameState, fid: string, news: string[]) {
  const f = state.factions[fid];
  f.court = (f.court ?? []).filter((id) => {
    const c = charById(state, id);
    return !!c && c.died === null && c.employer === fid && !!c.post;
  });
  for (const c of courtiers(state, fid)) {
    const leads = c.id === f.headId || c.id === f.army.commanderId;
    if (!leads && !postBlock(state, fid, c.post!)) continue;
    if (fid === state.playerId && !leads) news.push(`${fullName(state, c)} lost their post as ${postName(state, c.post!).toLowerCase()}.`);
    releaseIn(state, c);
  }
}

/** One faction's court for a season: wages, envoys, spies, loyalty. */
function courtOf(state: GameState, fid: string, rand: () => number, news: string[]) {
  const f = state.factions[fid];
  checkPosts(state, fid, news);
  const yours = fid === state.playerId;
  const bill = wageBill(state, fid);
  const unpaid = bill > 0 && f.credits < bill;
  if (bill) {
    f.credits -= Math.min(bill, Math.max(0, f.credits));
    if (yours) news.push(unpaid ? `Your court went unpaid this season.` : `You paid your court ${bill} credits.`);
  }
  for (const c of courtiers(state, fid)) {
    const post = c.post!;
    // Outsiders grow old and die like anyone.
    if (!isFamily(c, fid) && rand() < yearlyDeathChance(c, ageOf(c, state.turn)) / 4) {
      c.died = state.turn;
      if (yours) {
        const line = `${fullName(state, c)}, your ${postName(state, post).toLowerCase()}, died.`;
        news.push(line);
        chronicle(state, line);
      }
      releaseIn(state, c);
      continue;
    }
    if (post.kind === 'envoy') {
      const gain = COURT.envoyOpinion + Math.floor(effectiveSkills(c).diplomacy / COURT.envoyPer);
      if (opinion(state, post.target!, fid) < COURT.envoyCap) shiftOpinion(state, post.target!, fid, gain);
    }
    if (post.kind === 'spy' && rand() < caughtChance(state, c)) {
      const target = post.target!;
      shiftOpinion(state, target, fid, COURT.spyCaughtOpinion);
      const line = `${fullName(state, c)}, a spy for ${yours ? 'your house' : f.name}, was caught at the court of ${state.factions[target].name}.`;
      if (yours || target === state.playerId) {
        news.push(line);
        chronicle(state, line);
      }
      if (yours && !state.grievances.includes(target)) state.grievances.push(target);
      if (target === state.playerId && !state.claims.includes(fid)) state.claims.push(fid);
      // Caught spies are sent home in disgrace: family come back, notables are finished.
      releaseIn(state, c);
      c.seeking = undefined;
      continue;
    }
    if (isFamily(c, fid)) continue;
    // Loyalty drifts toward what their pay and the head's manner deserve.
    const target = loyaltyTarget(state, c, fid, unpaid);
    c.loyalty = Math.round((c.loyalty ?? COURT.loyaltyStart) + (target - (c.loyalty ?? COURT.loyaltyStart)) * COURT.loyaltyDrift);
    if (c.loyalty < COURT.quitBelow && rand() < COURT.quitChance) {
      if (yours) news.push(`${fullName(state, c)} left your court: ${postName(state, post).toLowerCase()} is empty.`);
      releaseIn(state, c);
      continue;
    }
    const wants = c.traits.includes('ambitious') || c.traits.includes('greedy');
    if (yours && !f.ai && wants && c.loyalty < COURT.raiseBelow && rand() < COURT.raiseChance && !state.events.some((e) => e.defId === 'raise')) raiseCard(state, c);
  }
}

/** The colony's notables: some give up looking, others come forward. */
export function refreshSeekers(state: GameState, rand: () => number) {
  for (const c of seekers(state)) {
    if (state.turn - c.seeking! < COURT.seekerSeasons) continue;
    c.seeking = undefined;
  }
  // Notables who are no one's anything are forgotten.
  const kept = new Set<number>();
  for (const c of state.characters) {
    if (c.spouse !== null) kept.add(c.spouse);
    for (const p of c.parents) kept.add(p);
  }
  for (const f of Object.values(state.factions)) {
    if (f.headId !== null) kept.add(f.headId);
    if (f.army.commanderId !== null) kept.add(f.army.commanderId);
  }
  state.characters = state.characters.filter((c) => !c.notable || c.employer || c.seeking !== undefined || kept.has(c.id) || c.household !== null || c.fate !== null);
  let n = seekers(state).length;
  while (n < COURT.seekers) {
    const [lo, hi] = COURT.seekerAge;
    const age = lo + Math.floor(rand() * (hi - lo + 1));
    const c: Character = { ...makePerson(state, 'colony', age, rand), id: state.nextCharId++ };
    const focus = SKILLS[Math.floor(rand() * SKILLS.length)].id;
    c.skills[focus] = Math.min(DYNASTY.maxSkill, c.skills[focus] + COURT.seekerFocus);
    c.seeking = state.turn;
    c.notable = true;
    state.characters.push(c);
    n++;
  }
}

/** One season for every court. Returns news lines for you. */
export function courtSeason(state: GameState, rand: () => number): string[] {
  const news: string[] = [];
  for (const f of Object.values(state.factions)) {
    if (!f.court) f.court = [];
    if (f.gone) {
      for (const c of courtiers(state, f.id)) releaseIn(state, c);
      continue;
    }
    if (!hasCourt(state, f.id)) continue;
    courtOf(state, f.id, rand, news);
    if (f.ai) aiCourt(state, f.id, rand, news);
  }
  refreshSeekers(state, rand);
  return news;
}

// ---------- The computer's courts ----------

/** What a post is worth to a computer-run house, given who would fill it. */
function postValue(state: GameState, fid: string, c: Character, post: Post): number {
  const skill = skillAt(c, post);
  switch (post.kind) {
    case 'minister': {
      const base = baseSkills(state, fid)[post.area!];
      const run = Math.min(DYNASTY.maxSkill, skill + Math.floor(base * COURT.headShare));
      let weight = COURT.aiAreaWeight[post.area!] ?? 0.5;
      if (post.area === 'war') weight += aggression(state, fid) * 1.5;
      if (post.area === 'intrigue' && spiedBy(state, fid)) weight += 1;
      return run - base >= COURT.aiMinisterGain ? (run - base) * 2 * weight : 0;
    }
    case 'director': {
      const t = state.tiles[post.index!];
      const def = BUILDINGS[t.building!];
      return skill >= 6 && Object.keys(def.outputs).length && !t.paused ? skill * 0.8 : 0;
    }
    case 'governor':
      return skill >= 4 ? 6 + skill * 0.5 : 0;
    case 'envoy': {
      // Peaceable houses send envoys to those who dislike them; warlike ones don't bother.
      const o = opinion(state, post.target!, fid);
      return aggression(state, fid) < 0.5 && o < -10 && o > -60 ? 4 + skill * 0.4 : 0;
    }
    case 'spy': {
      const sly = cunning(state, fid);
      return sly >= 0.4 && opinion(state, fid, post.target!) < 0 ? sly * 10 + skill * 0.4 : 0;
    }
  }
}

/** Whether anyone is known to keep a spy at this faction's court. */
function spiedBy(state: GameState, fid: string): boolean {
  return Object.values(state.factions).some((f) => f.id !== fid && !!agentIn(state, f.id, 'spy', fid));
}

/** The head's skills with advisors, before ministers. */
function baseSkills(state: GameState, fid: string): Record<SkillId, number> {
  const head = charById(state, state.factions[fid].headId);
  const out = Object.fromEntries(SKILLS.map((s) => [s.id, 0])) as Record<SkillId, number>;
  if (head && head.died === null) Object.assign(out, effectiveSkills(head));
  return out;
}

/**
 * A computer-run house fills a post now and then: family first (they cost
 * nothing), notables if it can spare the wage; and it may lure away another
 * house's restless courtier.
 */
function aiCourt(state: GameState, fid: string, rand: () => number, news: string[]) {
  const f = state.factions[fid];
  const bill = wageBill(state, fid);
  // Short of money: the least useful paid courtier goes.
  if (bill && f.credits < bill * COURT.aiFireSeasons) {
    const paid = courtiers(state, fid).filter((c) => !isFamily(c, fid));
    const worst = paid.sort((a, b) => postValue(state, fid, a, a.post!) / wageOf(a, fid) - postValue(state, fid, b, b.post!) / wageOf(b, fid))[0];
    if (worst) releaseIn(state, worst);
    return;
  }
  if (rand() > 0.35) return;
  const posts = openPosts(state, fid);
  const size = courtiers(state, fid).filter((c) => !isFamily(c, fid)).length;
  const [lo, hi] = COURT.aiMinisters;
  const room = lo + Math.floor(Math.max(0, f.credits - COURT.aiHireMargin) / 800);
  // At war, the money goes to the army.
  const atWar = state.wars.some((w) => w.attackers.includes(fid) || w.defenders.includes(fid));
  const canPay = !atWar && size < Math.min(hi, room) && f.credits > COURT.aiHireMargin + (bill + 25) * COURT.aiWageSeasons;
  let best: { c: Character; post: Post; v: number } | null = null;
  const pool = [...freeFamily(state, fid), ...(canPay ? seekers(state) : [])];
  for (const c of pool) {
    for (const post of posts) {
      let v = postValue(state, fid, c, post);
      if (!v) continue;
      if (!isFamily(c, fid)) v -= fairWage(c) * 0.15;
      if (v > 0 && (!best || v > best.v)) best = { c, post, v };
    }
  }
  if (best) {
    appointIn(state, fid, best.c, best.post);
    return;
  }
  // Lure: a restless courtier elsewhere, offered more.
  if (!canPay) return;
  for (const other of Object.values(state.factions)) {
    if (other.id === fid || other.gone) continue;
    for (const c of courtiers(state, other.id)) {
      if (isFamily(c, other.id) || (c.loyalty ?? 100) >= COURT.lureBelow) continue;
      const post = { ...c.post! };
      if (post.kind !== 'minister' || holderOf(state, fid, post)) continue;
      if (postValue(state, fid, c, post) <= 0 || rand() > COURT.lureChance) continue;
      const wage = Math.round(wageOf(c, other.id) * COURT.lureWage);
      if (other.id === state.playerId) news.push(`${fullName(state, c)}, your ${postName(state, c.post!).toLowerCase()}, was lured away by ${f.name} for ${wage} credits a season.`);
      releaseIn(state, c);
      appointIn(state, fid, c, post);
      c.wage = wage;
      return;
    }
  }
}

export { JOBS, type JobKind };
