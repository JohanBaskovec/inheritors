import { player } from './factions';
import { CLAN_LEADERS, CLAN_NAMES, CLANS, NATIVES } from '../data/clans';
import type { ActionResult } from './actions';
import { changeOpinion } from './contracts';
import { addGoods } from './effects';
import { chronicle } from './family';
import { distance, neighbors, toCoord } from './hex';
import { voices } from './spores';
import type { Clan, GameState } from './state';

const fail = (error: string): ActionResult => ({ ok: false, error });
const clamp = (n: number) => Math.max(-CLANS.opinionCap, Math.min(CLANS.opinionCap, Math.round(n * 10) / 10));

/** The Stewards care for the natives; the Industrialists want their land. */
const PROTECTORS = 'lindqvist';
const LAND_HUNGRY = 'okafor';

/** Places the Vael villages deep in the Weave's forests. */
export function newClans(state: GameState, rand: () => number) {
  const { width, height } = state;
  const coord = (i: number) => toCoord(i, width);
  const spots = state.tiles.flatMap((t, i) => {
    if (t.terrain !== 'forest' || t.building || t.owner) return [];
    if (distance(coord(i), coord(player(state).capital)) < CLANS.clearOfLanding) return [];
    const around = neighbors(i, width, height).filter((n) => state.tiles[n].terrain === 'forest').length;
    return around >= CLANS.minForestAround ? [i] : [];
  });
  const names = [...CLAN_NAMES];
  const leaders = [...CLAN_LEADERS];
  const take = <T>(list: T[]) => list.splice(Math.floor(rand() * list.length), 1)[0];
  state.clans = [];
  while (state.clans.length < CLANS.count && spots.length) {
    const village = take(spots);
    if (state.clans.some((c) => distance(coord(c.village), coord(village)) < CLANS.apart)) continue;
    const [lo, hi] = CLANS.people;
    state.clans.push({
      id: `clan${state.clans.length + 1}`,
      name: take(names),
      leader: take(leaders),
      village,
      people: lo + Math.floor(rand() * (hi - lo + 1)),
      opinion: 0,
      trade: false,
      hired: 0,
      allied: false,
      protected: false,
      gone: false,
      giftTurn: -99,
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
export function clanSeason(state: GameState): string[] {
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
  return news;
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
      changeOpinion(next, PROTECTORS, 10);
      changeOpinion(next, LAND_HUNGRY, -5);
      chronicle(next, `The house took the village of ${c.name} under its protection.`);
    } else {
      c.opinion = clamp(c.opinion - CLANS.unprotectOpinion);
      changeOpinion(next, PROTECTORS, -10);
    }
  });

export function canDisplace(state: GameState, c: Clan): string | null {
  if (player(state).army.target !== null) return 'The army is away at a siege';
  if (player(state).army.troops < CLANS.displaceTroops) return `Needs ${CLANS.displaceTroops} troops at home, you have ${player(state).army.troops}`;
  if (c.protected) return 'Lift your protection first';
  return null;
}

/** Drives a clan from its village by force. The Weave and the other clans never forget it. */
export const displace = (state: GameState, id: string) =>
  act(state, id, (c) => canDisplace(state, c), (next, c) => {
    c.gone = true;
    c.trade = false;
    c.hired = 0;
    c.allied = false;
    next.tiles[c.village].terrain = 'plains';
    next.weave.attitude = Math.max(-100, next.weave.attitude - CLANS.displaceWeave);
    next.weave.memory += CLANS.displaceWeave;
    for (const other of livingClans(next)) other.opinion = clamp(other.opinion - CLANS.displaceOthers);
    addGoods(next, 'biomass', CLANS.displaceLoot.biomass);
    addGoods(next, 'medicine', CLANS.displaceLoot.medicine);
    changeOpinion(next, PROTECTORS, -25);
    changeOpinion(next, LAND_HUNGRY, 10);
    chronicle(next, `The house drove ${c.name} from their village. The forest there was cut down.`);
  });
