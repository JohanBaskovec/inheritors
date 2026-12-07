import { DIPLOMACY as D } from '../data/diplomacy';
import { DYNASTY } from '../data/dynasty';
import type { ActionResult } from './actions';
import { agentIn, releaseIn } from './court';
import { ageOf, charById, chronicle, findHeir, fullName, livingFamily } from './family';
import { isMember } from './federation';
import { opinion, shiftOpinion } from './relations';
import { agendaOf, aggression } from './temper';
import { atWar, fieldStrength, inWar, joinWar, warsOf } from './war';
import type { Character, Deal, GameState, PendingEvent, War } from './state';

/**
 * Diplomacy between any two houses: gifts, trade agreements, lent workers,
 * alliances, protection and marriages. The computer's houses make and answer
 * offers by the same rules as you; an envoy at a house's court makes it
 * readier to agree, and an envoy or a spy tells you where it stands.
 */

export type Offer =
  | { kind: 'gift'; credits: number }
  | { kind: 'trade' }
  /** `lend`: the one asking lends; otherwise it asks to borrow. */
  | { kind: 'workers'; lend: boolean }
  | { kind: 'alliance' }
  /** `protect`: the one asking offers protection; otherwise it asks for it. */
  | { kind: 'protection'; protect: boolean }
  /** `who` of the house asking marries `spouse` of the other, who joins the asking house. */
  | { kind: 'marriage'; who: number; spouse: number };

const fail = (error: string): ActionResult => ({ ok: false, error });
const nameOf = (state: GameState, fid: string) => (fid === state.playerId ? 'your house' : (state.factions[fid]?.name ?? fid));
const Name = (state: GameState, fid: string) => (fid === state.playerId ? 'Your house' : (state.factions[fid]?.name ?? fid));
const party = (d: Deal, fid: string) => d.a === fid || d.b === fid;
const other = (d: Deal, fid: string) => (d.a === fid ? d.b : d.a);

/** Whether a faction deals with others: houses do. */
export function deals(state: GameState, fid: string): boolean {
  const f = state.factions[fid];
  return !!f && f.kind === 'house' && !f.gone;
}

export function dealsOf(state: GameState, fid: string): Deal[] {
  return state.deals.filter((d) => party(d, fid));
}

export function dealBetween(state: GameState, a: string, b: string, kind: Deal['kind']): Deal | undefined {
  return state.deals.find((d) => d.kind === kind && party(d, a) && party(d, b));
}

/** Allies, or one protecting the other: they stand together in war. */
export function pledged(state: GameState, a: string, b: string): boolean {
  return !!(dealBetween(state, a, b, 'alliance') || dealBetween(state, a, b, 'protection'));
}

/** Those a faction must defend when attacked: its allies and those it protects. */
export function defends(state: GameState, fid: string): string[] {
  return state.deals.flatMap((d) => (d.kind === 'alliance' && party(d, fid) ? [other(d, fid)] : d.kind === 'protection' && d.a === fid ? [d.b] : []));
}

/** Who stands by a faction when it is attacked: its allies and its protector. */
export function defenders(state: GameState, fid: string): string[] {
  return state.deals.flatMap((d) => (d.kind === 'alliance' && party(d, fid) ? [other(d, fid)] : d.kind === 'protection' && d.b === fid ? [d.a] : []));
}

/** Houses joined by a living married couple. */
export function kin(state: GameState, a: string, b: string): boolean {
  return state.characters.some(
    (c) => c.died === null && c.spouse !== null && ((c.household === a && c.house === b) || (c.household === b && c.house === a)) && charById(state, c.spouse)?.died === null,
  );
}

/** A faction's colonists with no work last season. */
function idle(state: GameState, fid: string): number {
  const c = state.factions[fid]?.lastReport?.colonists;
  return c ? Math.max(0, c.workers - c.employed) : 0;
}

/** Whether a faction's buildings stood idle for want of crews last season. */
function shortHanded(state: GameState, fid: string): boolean {
  return !!state.factions[fid]?.lastReport?.stopped.some((s) => /crew/.test(s.reason));
}

/** A house's strongest foe: one at war with it, or that hates it, by strength. */
function threat(state: GameState, fid: string): number {
  let worst = 0;
  for (const f of Object.values(state.factions)) {
    if (f.id === fid || f.gone || f.kind !== 'house') continue;
    if (atWar(state, f.id, fid) || opinion(state, f.id, fid) <= -30) worst = Math.max(worst, fieldStrength(state, f.id));
  }
  return worst;
}

/** Foes the two share: factions at war with or hated by both. */
function sharedFoe(state: GameState, a: string, b: string): boolean {
  return Object.keys(state.factions).some((x) => x !== a && x !== b && (atWar(state, a, x) || opinion(state, a, x) <= -30) && (atWar(state, b, x) || opinion(state, b, x) <= -30));
}

/** Why an offer can't be made at all, or null. */
export function offerBlock(state: GameState, from: string, to: string, offer: Offer): string | null {
  if (!deals(state, from) || !deals(state, to) || from === to) return 'They do not deal with you';
  if (atWar(state, from, to)) return 'You are at war';
  const f = state.factions[from];
  switch (offer.kind) {
    case 'gift':
      return f.credits < offer.credits ? `Costs ${offer.credits} credits, you have ${Math.floor(f.credits)}` : null;
    case 'trade':
      return dealBetween(state, from, to, 'trade') ? 'Already trading' : null;
    case 'workers': {
      if (state.deals.some((d) => d.kind === 'workers' && party(d, from) && party(d, to))) return 'Workers are already lent between you';
      const lender = offer.lend ? from : to;
      if (state.factions[lender].population < D.workers + 4) return offer.lend ? 'You have too few colonists' : 'They have too few colonists';
      const borrower = offer.lend ? to : from;
      if (state.factions[borrower].credits < D.workers * D.workerPay * 2) return offer.lend ? 'They cannot pay' : 'You cannot pay';
      return null;
    }
    case 'alliance':
      return dealBetween(state, from, to, 'alliance') ? 'Already allies' : dealBetween(state, from, to, 'protection') ? 'One of you already protects the other' : null;
    case 'protection': {
      if (pledged(state, from, to)) return 'Already bound to each other';
      const [protector, ward] = offer.protect ? [from, to] : [to, from];
      if (state.deals.some((d) => d.kind === 'protection' && d.b === ward)) return `${Name(state, ward)} already has a protector`;
      if (fieldStrength(state, protector) < Math.max(1, fieldStrength(state, ward)) * D.protectorStrength) return offer.protect ? 'Your army is not strong enough to protect them' : 'Their army is not strong enough to protect you';
      return null;
    }
    case 'marriage': {
      const a = charById(state, offer.who);
      const b = charById(state, offer.spouse);
      if (!a || !b || a.died !== null || b.died !== null) return 'No such person';
      if (a.household !== from || b.household !== to) return 'Not of the two houses';
      for (const c of [a, b]) {
        if (c.spouse !== null && charById(state, c.spouse)?.died === null) return `${c.name} is married`;
        if (ageOf(c, state.turn) < DYNASTY.adultAge + 2) return `${c.name} is too young`;
        if (ageOf(c, state.turn) > 50 && c.fate !== 'robot') return `${c.name} is past the age of matches`;
      }
      if (a.sex === b.sex) return 'The colony’s registry weds a man and a woman';
      return null;
    }
  }
}

/** How a house weighs an offer: a score (it agrees at 0 or more) and its reasons. */
export function answer(state: GameState, from: string, to: string, offer: Offer): { score: number; why: string[] } {
  const A = D.answer;
  const why: string[] = [];
  let score = opinion(state, to, from);
  if (agentIn(state, from, 'envoy', to)) {
    score += D.envoyBonus;
    why.push('your envoy speaks for you');
  }
  switch (offer.kind) {
    case 'gift':
      return { score: 100, why: ['a gift is always welcome'] };
    case 'trade':
      score += A.trade;
      if (agendaOf(state, to).id === 'merchants') {
        score += A.merchants;
        why.push('merchants love a trade deal');
      }
      break;
    case 'workers':
      if (offer.lend) {
        score += shortHanded(state, to) ? A.workersNeeded : A.workersNotNeeded;
        why.push(shortHanded(state, to) ? 'they are short of hands' : 'they have hands enough');
      } else {
        score += idle(state, to) >= D.workers ? A.workersSpare : A.workersNotNeeded;
        why.push(idle(state, to) >= D.workers ? 'they have idle colonists' : 'they need all their colonists');
      }
      break;
    case 'alliance':
      score += A.alliance - aggression(state, to) * 10;
      if (sharedFoe(state, from, to)) {
        score += A.sharedFoe;
        why.push('you share a foe');
      }
      if (defends(state, to).length >= D.maxAlliances) {
        score -= 100;
        why.push('they are bound to enough houses already');
      }
      break;
    case 'protection':
      if (offer.protect) {
        // Asked to accept a protector, and pay for it.
        score += A.protectAsk;
        if (threat(state, to) > fieldStrength(state, to)) {
          score += A.protectThreat;
          why.push('they feel threatened');
        } else why.push('they feel safe enough');
      } else {
        // Asked to protect: the tribute against the risk.
        score += A.protectOffer + aggression(state, to) * 10 - (warsOf(state, from).length ? 30 : 0);
        if (warsOf(state, from).length) why.push('you are at war');
      }
      break;
    case 'marriage': {
      score += A.marriage;
      const head = state.factions[to].headId;
      const heir = head !== null ? findHeir(state, head) : null;
      if (offer.spouse === head || offer.spouse === heir?.id) {
        score -= 200;
        why.push('they will not give up their head or heir');
      }
      break;
    }
  }
  if (score < 0 && !why.length) why.push('they do not think well enough of you');
  return { score, why };
}

/** What you know of how a house would answer: exactly with an envoy or a spy there, roughly otherwise. */
export function answerHint(state: GameState, to: string, offer: Offer): string {
  const { score, why } = answer(state, state.playerId, to, offer);
  const sure = !!(agentIn(state, state.playerId, 'envoy', to) || agentIn(state, state.playerId, 'spy', to));
  const reasons = why.length ? ` (${why.join('; ')})` : '';
  if (sure) return score >= 0 ? `They will agree${reasons}` : `They will refuse${reasons}`;
  if (score >= 25) return 'Likely to agree';
  if (score <= -25) return 'Unlikely to agree';
  return 'Hard to say: an envoy or a spy would know';
}

/** Marries two people of different houses: the spouse joins the house of the one asking. */
export function wed(state: GameState, a: Character, b: Character) {
  if (b.employer) releaseIn(state, b);
  for (const f of Object.values(state.factions)) if (f.army.commanderId === b.id) f.army.commanderId = null;
  a.spouse = b.id;
  b.spouse = a.id;
  b.household = a.household;
}

/** Puts an agreed offer into effect, on a state that is already the caller's to change. */
export function makeDeal(state: GameState, from: string, to: string, offer: Offer): string {
  const add = (kind: Deal['kind'], a: string, b: string, until: number | null, workers?: number) =>
    state.deals.push({ id: state.nextDealId++, kind, a, b, since: state.turn, until, ...(workers ? { workers } : {}) });
  let line = '';
  switch (offer.kind) {
    case 'gift':
      state.factions[from].credits -= offer.credits;
      state.factions[to].credits += offer.credits;
      shiftOpinion(state, to, from, Math.min(D.giftCap, Math.round((offer.credits / 10) * D.giftPer10)));
      line = `${Name(state, from)} sent ${nameOf(state, to)} a gift of ${offer.credits} credits.`;
      break;
    case 'trade':
      add('trade', from, to, state.turn + D.tradeSeasons);
      line = `${Name(state, from)} and ${nameOf(state, to)} agreed to trade for ${D.tradeSeasons / 4} years.`;
      break;
    case 'workers': {
      const [lender, borrower] = offer.lend ? [from, to] : [to, from];
      state.factions[lender].population -= D.workers;
      state.factions[borrower].population += D.workers;
      add('workers', lender, borrower, state.turn + D.workerSeasons, D.workers);
      line = `${Name(state, lender)} lent ${nameOf(state, borrower)} ${D.workers} workers for ${D.workerSeasons} seasons.`;
      break;
    }
    case 'alliance':
      add('alliance', from, to, null);
      line = `${Name(state, from)} and ${nameOf(state, to)} are allies now.`;
      break;
    case 'protection': {
      const [protector, ward] = offer.protect ? [from, to] : [to, from];
      add('protection', protector, ward, null);
      line = `${Name(state, protector)} took ${nameOf(state, ward)} under its protection, for ${D.tribute} credits a season.`;
      break;
    }
    case 'marriage': {
      const a = charById(state, offer.who)!;
      const b = charById(state, offer.spouse)!;
      wed(state, a, b);
      shiftOpinion(state, to, from, D.weddingOpinion);
      shiftOpinion(state, from, to, D.weddingOpinion);
      line = `${fullName(state, a)} of ${nameOf(state, from)} married ${fullName(state, b)} of ${nameOf(state, to)}.`;
      break;
    }
  }
  if (offer.kind !== 'gift') {
    shiftOpinion(state, to, from, 3);
    shiftOpinion(state, from, to, 3);
  }
  if (from === state.playerId || to === state.playerId || offer.kind === 'alliance' || offer.kind === 'marriage') chronicle(state, line);
  return line;
}

/** Ends an agreement; lent workers come home. */
export function endDeal(state: GameState, deal: Deal): void {
  state.deals = state.deals.filter((d) => d.id !== deal.id);
  if (deal.kind === 'workers' && deal.workers) {
    const back = Math.min(deal.workers, state.factions[deal.b]?.population ?? 0);
    if (state.factions[deal.b]) state.factions[deal.b].population -= back;
    if (state.factions[deal.a] && !state.factions[deal.a].gone) state.factions[deal.a].population += back;
  }
}

/** Why you can't make this offer now, or null. */
export function canOffer(state: GameState, to: string, offer: Offer): string | null {
  if (state.offersMade[to]?.turn === state.turn) return 'You have already put an offer to them this season';
  return offerBlock(state, state.playerId, to, offer);
}

/** You put an offer to a house; it answers at once. */
export function offerTo(state: GameState, to: string, offer: Offer): ActionResult {
  const error = canOffer(state, to, offer);
  if (error) return fail(error);
  const next = structuredClone(state);
  const { score, why } = answer(next, next.playerId, to, offer);
  let text: string;
  if (score >= 0) text = `They agreed. ${makeDeal(next, next.playerId, to, offer)}`;
  else text = `They refused: ${why.join('; ')}.`;
  next.offersMade[to] = { turn: next.turn, text };
  return { ok: true, state: next };
}

/** You end an agreement. Breaking an alliance or protection angers the other side. */
export function cancelDeal(state: GameState, dealId: number): ActionResult {
  const d = state.deals.find((x) => x.id === dealId);
  if (!d || !party(d, state.playerId)) return fail('No such agreement');
  const next = structuredClone(state);
  const deal = next.deals.find((x) => x.id === dealId)!;
  if (deal.kind === 'alliance' || deal.kind === 'protection') shiftOpinion(next, other(deal, next.playerId), next.playerId, -15);
  endDeal(next, deal);
  chronicle(next, `Your house ended its ${dealName(deal)} with ${next.factions[other(deal, next.playerId)].name}.`);
  return { ok: true, state: next };
}

export function dealName(d: Deal): string {
  return d.kind === 'trade' ? 'trade agreement' : d.kind === 'workers' ? 'loan of workers' : d.kind === 'alliance' ? 'alliance' : 'protection pact';
}

/** A deal from one side's view: "Trade with House Okafor, 6 seasons left". */
export function dealLine(state: GameState, d: Deal, fid: string): string {
  const o = state.factions[other(d, fid)]?.name ?? '?';
  const left = d.until !== null ? `, ${d.until - state.turn} seasons left` : '';
  switch (d.kind) {
    case 'trade':
      return `Trading with ${o}: +${D.tradeIncome} credits a season${left}`;
    case 'workers':
      return d.a === fid ? `${d.workers} workers lent to ${o}: +${(d.workers ?? 0) * D.workerPay} credits a season${left}` : `${d.workers} workers borrowed from ${o}: −${(d.workers ?? 0) * D.workerPay} credits a season${left}`;
    case 'alliance':
      return `Allied with ${o}: each defends the other`;
    case 'protection':
      return d.a === fid ? `Protecting ${o}: +${D.tribute} credits a season, and you defend them` : `Protected by ${o}: −${D.tribute} credits a season, and they defend you`;
  }
}

// ---------- War ----------

/**
 * A war has started: pacts between the two sides are broken (an oath-breaker
 * is remembered), and the defender's allies and protector come to its aid;
 * the attacker's allies may join it. You are asked on a card.
 */
export function pactsAtWar(state: GameState, war: War, news: string[], rand: () => number) {
  const [attacker] = war.attackers;
  const [defender] = war.defenders;
  for (const d of [...state.deals]) {
    if (!(party(d, attacker) && party(d, defender))) continue;
    endDeal(state, d);
    if (d.kind === 'alliance' || d.kind === 'protection') {
      shiftOpinion(state, defender, attacker, D.betrayal);
      for (const f of Object.keys(state.factions)) if (f !== attacker && f !== defender) shiftOpinion(state, f, attacker, D.betrayalOthers);
      const line = `${Name(state, attacker)} broke its ${dealName(d)} with ${nameOf(state, defender)} to make war on it.`;
      news.push(line);
      chronicle(state, line);
    }
  }
  const legal = (fid: string, foe: string) => !(isMember(state, fid) && isMember(state, foe)) && !atWar(state, fid, foe);
  for (const ally of defenders(state, defender)) {
    if (inWar(war, ally) || !legal(ally, attacker) || state.factions[ally]?.gone) continue;
    if (ally === state.playerId && !state.factions[ally].ai) {
      const deal = state.deals.find((d) => party(d, ally) && party(d, defender) && (d.kind === 'alliance' || d.kind === 'protection'))!;
      allyCard(state, war, defender, attacker, 'defenders', deal);
      continue;
    }
    joinWar(state, war, ally, 'defenders');
    news.push(`${Name(state, ally)} kept faith and stands with ${nameOf(state, defender)}.`);
  }
  for (const d of state.deals) {
    if (d.kind !== 'alliance' || !party(d, attacker)) continue;
    const ally = other(d, attacker);
    if (inWar(war, ally) || !legal(ally, defender) || state.factions[ally]?.gone) continue;
    if (ally === state.playerId && !state.factions[ally].ai) {
      allyCard(state, war, attacker, defender, 'attackers', null);
      continue;
    }
    if (rand() < 0.3 + aggression(state, ally) * 0.5) {
      joinWar(state, war, ally, 'attackers');
      news.push(`${Name(state, ally)} joined its ally ${nameOf(state, attacker)} in the war.`);
    }
  }
}

function allyCard(state: GameState, war: War, friend: string, foe: string, side: 'attackers' | 'defenders', deal: Deal | null) {
  const f = state.factions[friend];
  const card: PendingEvent = {
    id: state.nextEventId++,
    defId: 'call',
    title: side === 'defenders' ? `${f.name} is attacked` : `${f.name} goes to war`,
    text:
      side === 'defenders'
        ? `${state.factions[foe].name} has attacked ${f.name}. Your pact binds you to defend them; break it, and every house will hear of it.`
        : `Your ally ${f.name} has declared war on ${state.factions[foe].name} and asks you to join them.`,
    subjectId: f.headId,
    choices: [
      { label: side === 'defenders' ? 'Keep faith' : 'Join them', effects: [{ kind: 'joinWar', warId: war.id, side }, { kind: 'opinion', houseId: friend, amount: 15 }] },
      deal
        ? { label: 'Break the pact', effects: [{ kind: 'opinion', houseId: friend, amount: D.refusedCall }, { kind: 'endDeal', dealId: deal.id }] }
        : { label: 'Stay out of it', effects: [{ kind: 'opinion', houseId: friend, amount: -10 }] },
    ],
  };
  state.events.push(card);
}

/** Strength that would come to a house's aid: its allies' and protector's armies, at half weight. */
export function aidFor(state: GameState, fid: string): number {
  return defenders(state, fid).reduce((n, a) => n + (state.factions[a] && !state.factions[a].gone ? fieldStrength(state, a) * 0.5 : 0), 0);
}

// ---------- The season ----------

/** Payments, warmth and expiry of every agreement; kin warm to each other; the computer's houses look for deals. Returns news for you. */
export function diplomacySeason(state: GameState, rand: () => number): string[] {
  const news: string[] = [];
  const yours = (d: Deal) => party(d, state.playerId);
  for (const d of [...state.deals]) {
    const a = state.factions[d.a];
    const b = state.factions[d.b];
    if (!a || !b || a.gone || b.gone) {
      endDeal(state, d);
      continue;
    }
    if (d.kind === 'trade') {
      a.credits += D.tradeIncome;
      b.credits += D.tradeIncome;
      shiftOpinion(state, d.a, d.b, D.tradeOpinion);
      shiftOpinion(state, d.b, d.a, D.tradeOpinion);
    } else if (d.kind === 'workers') {
      const pay = (d.workers ?? 0) * D.workerPay;
      if (b.credits < pay) {
        endDeal(state, d);
        shiftOpinion(state, d.a, d.b, -10);
        if (yours(d)) news.push(`${d.b === state.playerId ? 'You could not pay' : `${b.name} could not pay`} for the lent workers; they went home.`);
        continue;
      }
      b.credits -= pay;
      a.credits += pay;
    } else if (d.kind === 'protection') {
      if (b.credits < D.tribute) {
        endDeal(state, d);
        shiftOpinion(state, d.a, d.b, -15);
        const line = `${Name(state, d.b)} could not pay ${nameOf(state, d.a)} its tribute: the protection is over.`;
        if (yours(d)) news.push(line);
        continue;
      }
      b.credits -= D.tribute;
      a.credits += D.tribute;
      shiftOpinion(state, d.a, d.b, D.pactOpinion);
      shiftOpinion(state, d.b, d.a, D.pactOpinion);
    } else {
      shiftOpinion(state, d.a, d.b, D.pactOpinion);
      shiftOpinion(state, d.b, d.a, D.pactOpinion);
    }
    if (d.until !== null && state.turn >= d.until) {
      endDeal(state, d);
      if (yours(d)) news.push(`Your ${dealName(d)} with ${state.factions[other(d, state.playerId)].name} has run its course.`);
    }
  }
  // Houses joined by marriage warm to each other.
  const houses = Object.values(state.factions).filter((f) => deals(state, f.id));
  for (const x of houses) for (const y of houses) if (x.id < y.id && kin(state, x.id, y.id)) {
    shiftOpinion(state, x.id, y.id, D.kinOpinion);
    shiftOpinion(state, y.id, x.id, D.kinOpinion);
  }
  for (const f of houses) if (f.ai) aiDiplomacy(state, f.id, rand, news);
  return news;
}

/** A computer-run house looks for one deal a season, now and then. */
function aiDiplomacy(state: GameState, fid: string, rand: () => number, news: string[]) {
  if (rand() >= D.aiChance) return;
  const f = state.factions[fid];
  const others = Object.values(state.factions).filter((o) => o.id !== fid && deals(state, o.id) && !atWar(state, fid, o.id));
  const strength = fieldStrength(state, fid);
  const wants: { to: string; offer: Offer; weight: number }[] = [];
  for (const o of others) {
    const fond = opinion(state, fid, o.id);
    const trading = state.deals.filter((d) => d.kind === 'trade' && party(d, fid)).length;
    if (fond >= D.tradeWant && trading < D.maxTrade + (agendaOf(state, fid).id === 'merchants' ? 1 : 0)) wants.push({ to: o.id, offer: { kind: 'trade' }, weight: 1 });
    if (fond >= D.allianceOpinion && defends(state, fid).length < D.maxAlliances) wants.push({ to: o.id, offer: { kind: 'alliance' }, weight: sharedFoe(state, fid, o.id) ? 3 : 1 });
    if (fond >= 0 && threat(state, fid) > strength * D.threatened && fieldStrength(state, o.id) > strength * D.protectorStrength) wants.push({ to: o.id, offer: { kind: 'protection', protect: false }, weight: 3 });
    if (shortHanded(state, fid) && idle(state, o.id) >= D.workers && fond >= -10) wants.push({ to: o.id, offer: { kind: 'workers', lend: false }, weight: 2 });
    if (idle(state, fid) >= D.workers + 2 && shortHanded(state, o.id) && fond >= -10) wants.push({ to: o.id, offer: { kind: 'workers', lend: true }, weight: 2 });
    const hostile = opinion(state, o.id, fid);
    if (hostile <= -30 && aggression(state, fid) < 0.4 && f.credits > D.aiGiftAbove && fieldStrength(state, o.id) > strength) wants.push({ to: o.id, offer: { kind: 'gift', credits: D.gifts[1] }, weight: 2 });
  }
  const open = wants.filter((w) => !offerBlock(state, fid, w.to, w.offer));
  if (!open.length) return;
  let roll = rand() * open.reduce((n, w) => n + w.weight, 0);
  const pick = open.find((w) => (roll -= w.weight) < 0) ?? open[open.length - 1];
  if (pick.to === state.playerId) {
    if (state.factions[state.playerId].ai) {
      if (answer(state, fid, pick.to, pick.offer).score >= 0) makeDeal(state, fid, pick.to, pick.offer);
      return;
    }
    if (pick.offer.kind === 'gift') {
      news.push(makeDeal(state, fid, pick.to, pick.offer));
      return;
    }
    if (rand() < D.aiToPlayer && !state.events.some((e) => e.defId === 'deal')) offerCard(state, fid, pick.offer);
    return;
  }
  if (answer(state, fid, pick.to, pick.offer).score >= 0) makeDeal(state, fid, pick.to, pick.offer);
}

/** A house puts an offer to you on a card. */
function offerCard(state: GameState, from: string, offer: Offer) {
  const f = state.factions[from];
  const text: Record<string, string> = {
    trade: `${f.name} proposes a trade agreement: ${D.tradeIncome} credits a season to each house for ${D.tradeSeasons / 4} years.`,
    alliance: `${f.name} proposes an alliance: each house defends the other when attacked, and may call the other to its wars.`,
    'protection-false': `${f.name} asks for your protection: ${D.tribute} credits a season to you, and you defend them when attacked.`,
    'protection-true': `${f.name} offers its protection: they defend you when attacked, for ${D.tribute} credits a season.`,
    'workers-false': `${f.name} asks to borrow ${D.workers} of your colonists for ${D.workerSeasons} seasons, paying ${D.workerPay} credits each a season.`,
    'workers-true': `${f.name} offers to lend you ${D.workers} workers for ${D.workerSeasons} seasons, at ${D.workerPay} credits each a season.`,
  };
  const key = offer.kind === 'protection' ? `protection-${offer.protect}` : offer.kind === 'workers' ? `workers-${offer.lend}` : offer.kind;
  const card: PendingEvent = {
    id: state.nextEventId++,
    defId: 'deal',
    title: `An offer from ${f.name}`,
    text: text[key] ?? `${f.name} makes an offer.`,
    subjectId: f.headId,
    choices: [
      { label: 'Agree', effects: [{ kind: 'deal', from, offer }] },
      { label: 'Decline', effects: [{ kind: 'opinion', houseId: from, amount: -3 }] },
    ],
  };
  state.events.push(card);
}

/** A match for a computer house's child: a willing friendly house's unmarried member, if any; else null. */
export function houseMatch(state: GameState, fid: string, c: Character, rand: () => number): Character | null {
  if (rand() >= D.houseMatch) return null;
  const options: Character[] = [];
  for (const o of Object.values(state.factions)) {
    if (o.id === fid || !deals(state, o.id) || !o.ai || opinion(state, fid, o.id) < 10) continue;
    for (const s of livingFamily(state, o.id)) {
      const offer: Offer = { kind: 'marriage', who: c.id, spouse: s.id };
      if (offerBlock(state, fid, o.id, offer) || answer(state, fid, o.id, offer).score < 0) continue;
      options.push(s);
    }
  }
  return options.length ? options[Math.floor(rand() * options.length)] : null;
}
