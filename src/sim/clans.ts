import { player } from './factions';
import { CLAN_LEADERS, CLAN_NAMES, CLANS, NATIVES, VAEL_NAMES, VAEL_WAY_BY_ID, VAEL_WAYS, type VaelWay } from '../data/clans';
import { DYNASTY } from '../data/dynasty';
import { TEMPER } from '../data/houses';
import { births, birthdays, yearlyDeathChance } from './dynasty';
import { ageOf, charById, effectiveSkills, findHeir, livingFamily } from './family';
import { houseDefs } from './houses';
import { addTrait, makePerson } from './people';
import { opinion, shiftOpinion } from './relations';
import { agendaOf, aggression, leader } from './temper';
import { fieldStrength, homeStrength } from './war';
import type { ActionResult } from './actions';
import { changeOpinion } from './contracts';
import { addGoods } from './effects';
import { chronicle } from './family';
import { distance, neighbors, toCoord } from './hex';
import { voices } from './spores';
import type { Character, Clan, GameState } from './state';

const fail = (error: string): ActionResult => ({ ok: false, error });
const clamp = (n: number) => Math.max(-CLANS.opinionCap, Math.min(CLANS.opinionCap, Math.round(n * 10) / 10));

/** Houses whose heads care for the natives, and those who want their land. */
const believes = (state: GameState, id: string) => (leader(state, id) ? agendaOf(state, id).id : houseDefs(state).find((h) => h.id === id)?.belief);
const protectors = (state: GameState) => houseDefs(state).filter((h) => !state.factions[h.id]?.gone && believes(state, h.id) === 'stewards').map((h) => h.id);
const landHungry = (state: GameState) => houseDefs(state).filter((h) => !state.factions[h.id]?.gone && believes(state, h.id) === 'industrialists').map((h) => h.id);
function houseMood(state: GameState, ids: string[], amount: number) {
  for (const id of ids) changeOpinion(state, id, amount);
}

/** A clan's way: its leader's belief. */
export function wayOf(state: GameState, c: Clan): VaelWay {
  return VAEL_WAY_BY_ID[charById(state, c.headId)?.belief ?? ''] ?? VAEL_WAYS[0];
}

/** 0 to 1: how readily a clan fights under its leader: its way, the leader's war skill and traits. */
export function clanAggression(state: GameState, c: Clan): number {
  const head = charById(state, c.headId);
  let a = wayOf(state, c).aggression;
  if (head) {
    a += effectiveSkills(head).war * TEMPER.perWar;
    for (const t of head.traits) a += TEMPER.aggression[t] ?? 0;
  }
  return Math.max(0, Math.min(1, a));
}

/** Warriors a clan can put in the field. */
export function warriors(c: Clan): number {
  return Math.round(c.people * CLANS.warriorShare);
}

/** What a clan thinks of a house. */
export function clanOpinion(c: Clan, state: GameState, fid: string): number {
  return fid === state.playerId ? c.opinion : (c.relations[fid] ?? 0);
}

export function shiftClan(state: GameState, c: Clan, fid: string, delta: number) {
  if (fid === state.playerId) c.opinion = clamp(c.opinion + delta);
  else c.relations[fid] = clamp((c.relations[fid] ?? 0) + delta);
}

/** A Vael person, named in their own tongue. */
function vael(state: GameState, clanId: string, age: number, way: string, rand: () => number): Character {
  const c: Character = { ...makePerson(state, clanId, age, rand), id: state.nextCharId++, household: clanId, belief: way };
  c.name = VAEL_NAMES[Math.floor(rand() * VAEL_NAMES.length)];
  addTrait(c.traits, 'touched');
  return c;
}

/** A clan's founding family: a leader of its way, a partner, and children. */
function clanFamily(state: GameState, clanId: string, way: string, rand: () => number): Character {
  const head = vael(state, clanId, 30 + Math.floor(rand() * 25), way, rand);
  head.skills.war += Math.floor(rand() * 6);
  const taken = new Set(state.clans.filter((x) => !x.gone).map((x) => x.leader));
  const free = CLAN_LEADERS.filter((n) => !taken.has(n));
  head.name = (free.length ? free : CLAN_LEADERS)[Math.floor(rand() * (free.length || CLAN_LEADERS.length))];
  const partner = vael(state, clanId, Math.max(20, ageOf(head, state.turn) - 4 + Math.floor(rand() * 8)), rand() < 0.7 ? way : VAEL_WAYS[Math.floor(rand() * VAEL_WAYS.length)].id, rand);
  partner.sex = head.sex === 'f' ? 'm' : 'f';
  head.spouse = partner.id;
  partner.spouse = head.id;
  state.characters.push(head, partner);
  const kids = 1 + Math.floor(rand() * 3);
  for (let k = 0; k < kids; k++) {
    const child = vael(state, clanId, Math.max(1, ageOf(partner, state.turn) - 20 - Math.floor(rand() * 10)), rand() < 0.75 ? way : partner.belief!, rand);
    child.parents = [head.id, partner.id];
    state.characters.push(child);
  }
  return head;
}

/** Places the Vael villages deep in the Weave's forests, each with a leader, a family and a way of life. */
export function newClans(state: GameState, rand: () => number) {
  const { width, height } = state;
  const coord = (i: number) => toCoord(i, width);
  const seats = Object.values(state.factions).map((f) => f.capital).filter((i) => i >= 0);
  const spots = state.tiles.flatMap((t, i) => {
    if (t.terrain !== 'forest' || t.building || t.owner) return [];
    if (seats.some((s) => distance(coord(i), coord(s)) < CLANS.clearOfLanding)) return [];
    const around = neighbors(i, width, height).filter((n) => state.tiles[n].terrain === 'forest').length;
    return around >= CLANS.minForestAround ? [i] : [];
  });
  const names = [...CLAN_NAMES];
  const take = <T>(list: T[]) => list.splice(Math.floor(rand() * list.length), 1)[0];
  const [few, many] = CLANS.count;
  const count = few + Math.floor(rand() * (many - few + 1));
  state.clans = [];
  while (state.clans.length < count && spots.length) {
    const village = take(spots);
    if (state.clans.some((c) => distance(coord(c.village), coord(village)) < CLANS.apart)) continue;
    const [lo, hi] = CLANS.people;
    const id = `clan${state.clans.length + 1}`;
    const way = VAEL_WAYS[Math.floor(rand() * VAEL_WAYS.length)].id;
    const head = clanFamily(state, id, way, rand);
    state.clans.push({
      id,
      name: take(names),
      leader: head.name,
      village,
      people: lo + Math.floor(rand() * (hi - lo + 1)),
      opinion: 0,
      trade: false,
      hired: 0,
      allied: false,
      protected: false,
      gone: false,
      giftTurn: -99,
      headId: head.id,
      relations: {},
    });
  }
}

export const livingClans = (state: GameState) => state.clans.filter((c) => !c.gone);
export const clanById = (state: GameState, id: string) => state.clans.find((c) => c.id === id && !c.gone);

/** The clan whose village stands on this hex. */
export function clanAt(state: GameState, index: number): Clan | undefined {
  return livingClans(state).find((c) => c.village === index);
}

/** Why nothing may be built, paved or cleared here because of a village, or null. */
export function villageBlock(state: GameState, index: number): string | null {
  const here = clanAt(state, index);
  if (here) return `The village of ${here.name}`;
  const near = neighbors(index, state.width, state.height);
  const guarded = livingClans(state).find((c) => c.protected && near.includes(c.village));
  return guarded ? `Protected land of ${guarded.name}` : null;
}

export function hiredWorkers(state: GameState): number {
  return livingClans(state).reduce((sum, c) => sum + c.hired, 0);
}

export function wages(state: GameState): number {
  return hiredWorkers(state) * CLANS.wage;
}

/** Warriors your allies bring to a battle, in troops. */
export function allyStrength(state: GameState): number {
  return livingClans(state).reduce((sum, c) => sum + (c.allied ? Math.round(c.people * CLANS.allyStrength) : 0), 0);
}

export function maxHire(c: Clan): number {
  return Math.max(1, Math.floor(c.people * CLANS.hireShare));
}

/** What the clan's trade would cost this season. */
export function tradeCost(state: GameState): number {
  const p = state.market.prices;
  return Math.round(((p.biomass ?? 0) * CLANS.tradeBiomass + (p.medicine ?? 0) * CLANS.tradeMedicine) * CLANS.tradePriceShare);
}

/** Buildings near a village. */
function nearBuildings(state: GameState, c: Clan): number {
  const here = toCoord(c.village, state.width);
  return state.tiles.filter((t, i) => t.building && t.owner === state.playerId && distance(here, toCoord(i, state.width)) <= CLANS.nearRadius).length;
}

/** Clearing forest at `index`: the clans revere the Weave. */
export function clansHearClearing(state: GameState, index: number) {
  const at = toCoord(index, state.width);
  for (const c of livingClans(state)) {
    const near = distance(at, toCoord(c.village, state.width)) <= CLANS.nearRadius;
    c.opinion = clamp(c.opinion - (near ? CLANS.clearNear : CLANS.clearAnywhere));
  }
}

export function changeClanOpinion(state: GameState, id: string, amount: number) {
  const c = clanById(state, id);
  if (c) c.opinion = clamp(c.opinion + amount);
}

/**
 * One season with the clans: their opinions drift with the Weave and your
 * buildings, trade is paid for, wages are paid and hired Vael leave unhappy
 * employers, alliances hold or break. Returns news lines.
 */
export function clanSeason(state: GameState, rand: () => number = () => 0.5): string[] {
  const news: string[] = [];
  for (const c of livingClans(state)) {
    let delta = state.weave.attitude * CLANS.weaveShare - nearBuildings(state, c) * CLANS.perNearBuilding;
    if (c.protected) delta += CLANS.protectGrowth;
    if (c.trade) {
      const cost = tradeCost(state);
      if (c.opinion < CLANS.tradeMin - 10) {
        c.trade = false;
        news.push(`${c.name} will no longer trade with you.`);
      } else if (player(state).credits < cost) {
        c.trade = false;
        news.push(`There was no money to pay ${c.name}; the trade stopped.`);
      } else {
        player(state).credits -= cost;
        addGoods(state, 'biomass', CLANS.tradeBiomass);
        addGoods(state, 'medicine', CLANS.tradeMedicine);
        delta += CLANS.tradeOpinion;
      }
    }
    if (c.hired) {
      const pay = c.hired * CLANS.wage;
      if (c.opinion < 0 || player(state).credits < pay) {
        news.push(`The ${c.hired} ${NATIVES.plural} from ${c.name} walked back to the forest.`);
        c.hired = 0;
      } else player(state).credits -= pay;
    }
    if (c.allied) {
      state.weave.attitude = Math.min(100, state.weave.attitude + CLANS.allyWeave);
      if (c.opinion < CLANS.allyKeep) {
        c.allied = false;
        news.push(`${c.name} has broken its alliance with your house.`);
        chronicle(state, `${c.name} broke its alliance with the house.`);
      }
    }
    if (c.protected) state.weave.attitude = Math.min(100, state.weave.attitude + CLANS.protectWeave);
    c.opinion = clamp(c.opinion + delta);
  }
  for (const c of livingClans(state)) {
    news.push(...clanFamilySeason(state, c, rand));
    clanLife(state, c, rand, news);
  }
  return news;
}

/**
 * A clan's family for a season: the old die and the leader's heir takes over
 * (the clan then acts as the new leader does), children are born, grow up and
 * marry within the clan. Returns news lines.
 */
function clanFamilySeason(state: GameState, c: Clan, rand: () => number): string[] {
  const news: string[] = [];
  const way = wayOf(state, c);
  for (const p of livingFamily(state, c.id)) {
    if (rand() >= yearlyDeathChance(p, ageOf(p, state.turn)) / 4) continue;
    p.died = state.turn;
    if (p.id !== c.headId) continue;
    const heir = findHeir(state, p.id) ?? livingFamily(state, c.id).filter((x) => ageOf(x, state.turn) >= DYNASTY.adultAge).sort((a, b) => a.born - b.born)[0];
    const next = heir ?? clanFamily(state, c.id, way.id, rand);
    c.headId = next.id;
    c.leader = next.name;
    const now = wayOf(state, c);
    news.push(`${p.name} of ${c.name} has died. ${next.name} leads the clan now${now.id !== way.id ? `, and they are ${now.name.toLowerCase()}, not ${way.name.toLowerCase()}` : ''}.`);
  }
  births(state, c.id, rand, []);
  for (const k of livingFamily(state, c.id)) {
    if (k.born === state.turn && k.parents.length) {
      k.name = VAEL_NAMES[Math.floor(rand() * VAEL_NAMES.length)];
      addTrait(k.traits, 'touched');
    }
  }
  for (const grown of birthdays(state, c.id, rand)) grown.educated = true;
  for (const p of livingFamily(state, c.id)) {
    const age = ageOf(p, state.turn);
    if (age < DYNASTY.adultAge + 2 || age > 45 || (p.spouse !== null && charById(state, p.spouse)?.died === null) || rand() >= CLANS.matchChance) continue;
    const partner = vael(state, c.id, Math.max(DYNASTY.adultAge + 2, age - 3 + Math.floor(rand() * 6)), rand() < 0.6 ? p.belief! : VAEL_WAYS[Math.floor(rand() * VAEL_WAYS.length)].id, rand);
    partner.sex = p.sex === 'f' ? 'm' : 'f';
    partner.spouse = p.id;
    p.spouse = partner.id;
    state.characters.push(partner);
  }
  return news;
}

/** Houses with buildings within a clan's reach. */
function inReach(state: GameState, c: Clan): Map<string, number[]> {
  const at = toCoord(c.village, state.width);
  const out = new Map<string, number[]>();
  state.tiles.forEach((t, i) => {
    if (!t.building || !t.owner || state.factions[t.owner]?.kind !== 'house' || state.factions[t.owner].gone) return;
    if (distance(at, toCoord(i, state.width)) > CLANS.raidReach) return;
    out.set(t.owner, [...(out.get(t.owner) ?? []), i]);
  });
  return out;
}

/**
 * A clan's season among the houses, as its leader would have it: it warms to
 * houses that leave its forest alone and cools toward those that build close;
 * traders deal with friendly houses; raiders, and any clan that hates a house,
 * raid its stores; and a house raided into hatred may drive the clan out.
 */
function clanLife(state: GameState, c: Clan, rand: () => number, news: string[]) {
  const way = wayOf(state, c);
  const here = toCoord(c.village, state.width);
  const yours = state.playerId;
  // Every other house: buildings near the village trouble the clan, the more so if reverent.
  for (const f of Object.values(state.factions)) {
    if (f.id === yours || f.kind !== 'house' || f.gone) continue;
    const near = state.tiles.filter((t, i) => t.building && t.owner === f.id && distance(here, toCoord(i, state.width)) <= CLANS.nearRadius).length;
    shiftClan(state, c, f.id, -near * CLANS.perNearBuilding * way.reverence + (near ? 0 : 0.2));
  }
  // Growth.
  if (state.turn % CLANS.growEvery === 0 && c.people < CLANS.maxPeople) c.people++;
  // Trade with the computer's houses that think well of them.
  if (way.trade > 0 && rand() < way.trade) {
    const partners = Object.values(state.factions)
      .filter((f) => f.id !== yours && f.kind === 'house' && !f.gone && f.ai && clanOpinion(c, state, f.id) >= 0 && f.capital >= 0)
      .sort((a, b) => clanOpinion(c, state, b.id) - clanOpinion(c, state, a.id))
      .slice(0, CLANS.tradePartners);
    for (const f of partners) {
      const cost = tradeCost(state);
      if (f.credits < cost * 4) continue;
      f.credits -= cost;
      const stock = state.tiles[f.capital].stock;
      stock.biomass = (stock.biomass ?? 0) + CLANS.tradeBiomass;
      stock.medicine = (stock.medicine ?? 0) + CLANS.tradeMedicine;
      shiftClan(state, c, f.id, CLANS.tradeOpinion);
    }
  }
  // A house the clan has raided into hatred, with the army and the temper for it, drives the clan out.
  for (const f of Object.values(state.factions)) {
    if (!f.ai || f.kind !== 'house' || f.gone || f.army.target !== null) continue;
    if (opinion(state, f.id, c.id) > CLANS.retaliateHatred || aggression(state, f.id) < CLANS.retaliateAggression) continue;
    if (fieldStrength(state, f.id) < Math.max(3, warriors(c) * way.defence) * CLANS.retaliateStrength) continue;
    driveOut(state, c, f.id);
    news.push(`${f.name} drove ${c.name} from their village after one raid too many.`);
    return;
  }
  // Raids.
  if (c.raidTurn === state.turn) return;
  const temper = clanAggression(state, c);
  const reach = inReach(state, c);
  let target: string | null = null;
  let weakest = Infinity;
  for (const [fid] of reach) {
    if (fid === yours && state.factions[yours].kind !== 'house') continue;
    const fond = clanOpinion(c, state, fid);
    const chance = CLANS.raidChance * way.raid + (fond <= CLANS.hostileAt ? CLANS.raidHatred * temper : 0);
    if (fond >= CLANS.friendlyAt || rand() >= chance) continue;
    const guard = homeStrength(state, fid);
    if (guard < weakest) {
      weakest = guard;
      target = fid;
    }
  }
  if (!target) return;
  c.raidTurn = state.turn;
  const theirs = target === yours;
  if (weakest >= warriors(c) * CLANS.raidRepel) {
    c.people = Math.max(4, c.people - 1);
    shiftOpinion(state, target, c.id, CLANS.raidAnger / 2);
    if (theirs) news.push(`Warriors of ${c.name} raided your stores by night and were driven off.`);
    return;
  }
  // Carry off food and goods from the nearest stores.
  let left = CLANS.raidTake;
  const taken: Record<string, number> = {};
  for (const i of reach.get(target)!.sort((a, b) => distance(here, toCoord(a, state.width)) - distance(here, toCoord(b, state.width)))) {
    const stock = state.tiles[i].stock;
    for (const r of ['food', 'biomass', 'medicine', 'parts', 'alloy'] as const) {
      const n = Math.min(left, Math.floor(stock[r] ?? 0));
      if (!n) continue;
      stock[r] = (stock[r] ?? 0) - n;
      taken[r] = (taken[r] ?? 0) + n;
      left -= n;
    }
    if (!left) break;
  }
  const what = Object.entries(taken).map(([r, n]) => `${n} ${r}`).join(', ') || 'nothing worth taking';
  shiftOpinion(state, target, c.id, CLANS.raidAnger);
  if (theirs) {
    const line = `Warriors of ${c.name} raided your stores and carried off ${what}.`;
    news.push(line);
    chronicle(state, line);
  }
}

/** A house drives a clan out by force: the village and its forest are gone, and every other clan turns against that house. */
export function driveOut(state: GameState, c: Clan, fid: string) {
  c.gone = true;
  c.trade = false;
  c.hired = 0;
  c.allied = false;
  state.tiles[c.village].terrain = 'plains';
  for (const other of livingClans(state)) shiftClan(state, other, fid, -CLANS.displaceOthers);
  for (const p of livingFamily(state, c.id)) p.household = null;
  chronicle(state, `${fid === state.playerId ? 'The house' : state.factions[fid].name} drove ${c.name} from their village. The forest there was cut down.`);
}

// --- Actions -----------------------------------------------------------------

function act(state: GameState, id: string, check: (c: Clan) => string | null, change: (next: GameState, c: Clan) => void): ActionResult {
  const c = clanById(state, id);
  if (!c) return fail('That clan is gone');
  const error = check(c);
  if (error) return fail(error);
  const next = structuredClone(state);
  change(next, clanById(next, id)!);
  return { ok: true, state: next };
}

export function canGift(state: GameState, c: Clan): string | null {
  if (c.giftTurn === state.turn) return 'Already sent a gift this season';
  if (player(state).credits < CLANS.giftCost) return `Costs ${CLANS.giftCost} credits, you have ${player(state).credits}`;
  return null;
}

export const gift = (state: GameState, id: string) =>
  act(state, id, (c) => canGift(state, c), (next, c) => {
    player(next).credits -= CLANS.giftCost;
    c.giftTurn = next.turn;
    c.opinion = clamp(c.opinion + CLANS.giftOpinion);
  });

export function canTrade(c: Clan): string | null {
  return c.opinion < CLANS.tradeMin ? `They trade only with friends (opinion ${CLANS.tradeMin}+)` : null;
}

export const setTrade = (state: GameState, id: string, on: boolean) =>
  act(state, id, (c) => (on ? canTrade(c) : null), (_next, c) => {
    c.trade = on;
  });

export function canHire(c: Clan, n: number): string | null {
  if (c.opinion < CLANS.hireMin) return `They work only for friends (opinion ${CLANS.hireMin}+)`;
  if (c.hired + n > maxHire(c)) return `At most ${maxHire(c)} of them will leave the village`;
  return null;
}

export const hire = (state: GameState, id: string, n: number) =>
  act(state, id, (c) => (n > 0 ? canHire(c, n) : c.hired + n < 0 ? 'None hired' : null), (_next, c) => {
    c.hired += n;
  });

export function canAlly(state: GameState, c: Clan): string | null {
  if (c.allied) return 'Already allies';
  if (!voices(state).length) return 'Needs a Touched member of the family to speak for you';
  if (c.opinion < CLANS.allyMin) return `They ally only with close friends (opinion ${CLANS.allyMin}+)`;
  return null;
}

export const ally = (state: GameState, id: string) =>
  act(state, id, (c) => canAlly(state, c), (next, c) => {
    c.allied = true;
    chronicle(next, `The house became allies of ${c.name}, a ${NATIVES.name} clan.`);
  });

export function canProtect(state: GameState, c: Clan): string | null {
  if (c.protected) return null;
  const blocked = neighbors(c.village, state.width, state.height).find((n) => state.tiles[n].building || state.tiles[n].road);
  return blocked !== undefined ? 'Your buildings or roads already stand next to the village' : null;
}

export const setProtected = (state: GameState, id: string, on: boolean) =>
  act(state, id, (c) => (on ? canProtect(state, c) : null), (next, c) => {
    if (on === c.protected) return;
    c.protected = on;
    if (on) {
      c.opinion = clamp(c.opinion + CLANS.protectOpinion);
      houseMood(next, protectors(next), 10);
      houseMood(next, landHungry(next), -5);
      chronicle(next, `The house took the village of ${c.name} under its protection.`);
    } else {
      c.opinion = clamp(c.opinion - CLANS.unprotectOpinion);
      houseMood(next, protectors(next), -10);
    }
  });

export function canDisplace(state: GameState, c: Clan): string | null {
  if (player(state).army.target !== null) return 'The army is away at a siege';
  const need = Math.max(CLANS.displaceTroops, Math.ceil(warriors(c) * wayOf(state, c).defence));
  if (player(state).army.troops < need) return `Needs ${need} troops at home, you have ${player(state).army.troops}`;
  if (c.protected) return 'Lift your protection first';
  return null;
}

/** Drives a clan from its village by force. The Weave and the other clans never forget it. */
export const displace = (state: GameState, id: string) =>
  act(state, id, (c) => canDisplace(state, c), (next, c) => {
    driveOut(next, c, next.playerId);
    next.weave.attitude = Math.max(-100, next.weave.attitude - CLANS.displaceWeave);
    next.weave.memory += CLANS.displaceWeave;
    addGoods(next, 'biomass', CLANS.displaceLoot.biomass);
    addGoods(next, 'medicine', CLANS.displaceLoot.medicine);
    houseMood(next, protectors(next), -25);
    houseMood(next, landHungry(next), 10);
  });
