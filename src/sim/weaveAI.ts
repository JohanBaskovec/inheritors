import { BUILDINGS, type BuildingId } from '../data/buildings';
import { TIER_LIST } from '../data/tiers';
import { CLANS } from '../data/clans';
import { ORGANS, WEAVE, WEAVE_AI as A, weaveMood } from '../data/weave';
import { place, wants } from './ai';
import { livingClans, shiftClan } from './clans';
import { holdings, player } from './factions';
import { chronicle } from './family';
import { sees } from './fog';
import { distance, neighbors, toCoord } from './hex';
import { weaveDead } from './mystery';
import { canCommune, communionCard, pactActive } from './spores';
import type { GameState } from './state';
import { agendaOf, aggression } from './temper';
import { forestCount, forestNeighbours, seasonHarm } from './weave';

/**
 * The Weave as a player in the house campaign. It thinks slowly: once a year
 * it takes its turn as it does in its own campaign, spending biomass and
 * spores on forest, organs, overgrowth, storms, whispers and pacts. It sees
 * what touches its forest, and it regards every house apart.
 */

export const isOrgan = (b: BuildingId | null | undefined) => !!b && ORGANS.includes(b);

const clamp = (n: number, lo = -100, hi = 100) => Math.max(lo, Math.min(hi, n));
const round1 = (n: number) => Math.round(n * 10) / 10;
const isForest = (s: GameState, i: number) => s.tiles[i].terrain === 'forest';
const near = (s: GameState, a: number, b: number, r: number) => distance(toCoord(a, s.width), toCoord(b, s.width)) <= r;
const village = (s: GameState, i: number) => livingClans(s).some((c) => c.village === i);

/** The computer's houses still on the planet. */
function aiHouses(state: GameState): string[] {
  return Object.values(state.factions)
    .filter((f) => f.kind === 'house' && f.id !== state.playerId && !f.gone)
    .map((f) => f.id);
}

/** Every house the Weave deals with, yours first. */
function allHouses(state: GameState): string[] {
  return [state.playerId, ...aiHouses(state)];
}

/** How the Weave regards a house, −100 to 100. Yours is its attitude toward you. */
export function weaveRegard(state: GameState, fid: string): number {
  if (fid === state.playerId) return state.weave.attitude;
  const r = state.weave.regard?.[fid];
  if (r !== undefined) return r;
  return agendaOf(state, fid).id === 'stewards' ? A.stewardStart : 0;
}

/** Changes how the Weave regards a house. Harm to your house is remembered. */
export function shiftRegard(state: GameState, fid: string, amount: number) {
  if (fid === state.playerId) {
    state.weave.attitude = clamp(state.weave.attitude + amount);
    if (amount < 0) state.weave.memory += -amount;
    return;
  }
  state.weave.regard[fid] = round1(clamp(weaveRegard(state, fid) + amount));
}

/** Whether a house is bound by a pact with the Weave. */
export function weavePact(state: GameState, fid: string): boolean {
  if (fid === state.playerId) return pactActive(state);
  return (state.weave.pacts[fid] ?? 0) > state.turn;
}

/** The Weave's organs: on its forest, owned by no house. */
export function organs(state: GameState, id?: BuildingId): number[] {
  return state.tiles.flatMap((t, i) => (isOrgan(t.building) && (!id || t.building === id) && isForest(state, i) && !t.owner ? [i] : []));
}

/** The year's income. */
export function weaveIncome(state: GameState): { biomass: number; spores: number } {
  return {
    biomass: Math.floor(forestCount(state) * A.biomassPerForest + organs(state, 'digester').length * A.biomassPerDigester),
    spores: A.sporesBase + organs(state, 'spore_tower').length * A.sporesPerTower + livingClans(state).length * A.sporesPerClan,
  };
}

/** How many organs it can keep, growing with the years. */
export function organCap(state: GameState): number {
  return Math.min(A.organsMax, A.organsBase + Math.floor(state.turn / 4 / A.organsEvery));
}

/** Buildings of a house that stand at the forest's edge and trouble it. */
function edgeBuildings(state: GameState, fid: string): number[] {
  return holdings(state, fid).flatMap((h) =>
    !WEAVE.gentle.includes(h.kind) && neighbors(h.index, state.width, state.height).some((n) => isForest(state, n)) ? [h.index] : [],
  );
}

/**
 * Works at the forest's edge that trouble it, which its creatures can reach:
 * outlying ones, never a seat, nor what keeps a house's people alive, nor
 * what lives gently beside it. The most automated first: they poison it most.
 */
export function overgrowTargets(state: GameState, fid: string): number[] {
  const seat = state.factions[fid]?.capital ?? -1;
  const tier = (i: number) => TIER_LIST.findIndex((t) => t.id === state.tiles[i].tier);
  // Only outlying works, touching at most one other building or road of the house: taking one never cuts a network in two.
  const outlying = (i: number) =>
    neighbors(i, state.width, state.height).filter((n) => state.tiles[n].owner === fid && (state.tiles[n].building || state.tiles[n].road)).length <= 1;
  const works = edgeBuildings(state, fid).filter((i) => i !== seat && !A.spares.includes(state.tiles[i].building!) && outlying(i));
  const worst = Math.max(-1, ...works.map(tier));
  return works.filter((i) => tier(i) === worst);
}

/** What a storm or an overgrowth costs a house: a share of its credits, up to a cap. */
const loss = (credits: number, cap: number) => Math.min(cap, Math.floor(Math.max(0, credits) * 0.25));

const dens = (state: GameState, index: number) => organs(state, 'den').filter((d) => near(state, d, index, A.denRadius)).length;

export function overgrowStrength(state: GameState, index: number): number {
  return A.overgrowBase + dens(state, index) * A.denStrength;
}

export function holdingDefence(state: GameState, index: number): number {
  const f = state.factions[state.tiles[index].owner ?? ''];
  return f ? Math.max(A.minDefence, Math.round(f.army.troops * A.holdingDefence)) : 0;
}

/** Spore towers near a house's holdings, up to the most that count. */
export function towersNear(state: GameState, fid: string): number {
  const held = holdings(state, fid).map((h) => h.index);
  return Math.min(A.towersPerHouse, organs(state, 'spore_tower').filter((t) => held.some((h) => near(state, t, h, A.towerRadius))).length);
}

/** Forest hexes an organ could grow on. */
function organSpots(state: GameState): number[] {
  return state.tiles.flatMap((t, i) => (t.terrain === 'forest' && !t.building && !t.owner && !village(state, i) && state.mystery.heart !== i ? [i] : []));
}

function pick<T>(items: T[], score: (x: T) => number, rand: () => number): T | undefined {
  let best: T | undefined;
  let top = -Infinity;
  for (const x of items) {
    const s = score(x) + rand() * 0.5;
    if (s > top) [best, top] = [x, s];
  }
  return best;
}

/** Whether a house wants to build and finds no open land in reach for any of it. */
function landShort(state: GameState, fid: string): boolean {
  const want = wants(state, fid);
  return want.length > 0 && want.every((b) => place(state, fid, b, { budget: Infinity, probe: true }) === null);
}

/** A house cuts a forest hex: an organ there dies, dens nearby bite, and the Weave and the Vael remember. */
function cut(state: GameState, fid: string, i: number) {
  const t = state.tiles[i];
  t.terrain = 'plains';
  if (isOrgan(t.building)) t.building = null;
  const f = state.factions[fid];
  if (dens(state, i)) f.army.troops = Math.max(0, f.army.troops - A.denLosses);
  shiftRegard(state, fid, -A.clearHarm);
  for (const c of livingClans(state)) if (near(state, c.village, i, CLANS.nearRadius)) shiftClan(state, c, fid, -CLANS.clearNear);
}

/** A computer-run house out of land, or at war with the forest, cuts into it. */
function houseCuts(state: GameState, fid: string, rand: () => number, news: string[]) {
  const f = state.factions[fid];
  if (weavePact(state, fid) || (state.weave.touched[fid] ?? 0) >= A.touchedGentle || agendaOf(state, fid).id === 'stewards') return;
  if (f.credits < A.clearAbove + A.clearCost) return;
  const angry = weaveRegard(state, fid) <= A.overgrowAt;
  if (rand() >= A.clearChance + aggression(state, fid) * A.clearPerAggression + (angry ? 0.05 : 0)) return;
  const short = landShort(state, fid);
  if (!short && !angry) return;
  const held = new Set(state.tiles.flatMap((t, i) => (t.owner === fid ? [i] : [])));
  const edge = [...new Set([...held].flatMap((i) => neighbors(i, state.width, state.height)))].filter(
    (i) => isForest(state, i) && !state.tiles[i].owner && !village(state, i) && state.mystery.heart !== i,
  );
  const i = pick(edge, (x) => (state.tiles[x].building ? -1 : 0), rand);
  if (i === undefined) return;
  cut(state, fid, i);
  if (short) state.tiles[i].owner = fid;
  f.credits -= A.clearCost;
  if (sees(state, i, state.playerId)) news.push(`${f.name} ${short ? 'cut down the forest at its edge to build' : 'burned the forest at its edge'}.`);
}

/** Each season it is hurt by a house's pollution and by its buildings at the forest's edge, and calms when left alone. */
function regardSeason(state: GameState, fid: string) {
  const f = state.factions[fid];
  const harm = seasonHarm(f.lastReport?.pollution ?? 0, edgeBuildings(state, fid).length);
  let r = weaveRegard(state, fid) - harm + (state.weave.touched[fid] ?? 0) * A.regardPerTouched;
  const cap = weavePact(state, fid) ? 100 : WEAVE.calmCap;
  if (r < cap) r = Math.min(cap, r + WEAVE.calm);
  state.weave.regard[fid] = round1(clamp(r));
}

// --- Its year ------------------------------------------------------------------

function touchedYear(state: GameState) {
  for (const fid of aiHouses(state)) {
    const gain = towersNear(state, fid) * A.towerTouched;
    state.weave.touched[fid] = clamp(round1((state.weave.touched[fid] ?? 0) + gain - A.touchedDecay), 0, 100);
  }
}

function pacts(state: GameState, news: string[]) {
  const w = state.weave;
  for (const [fid, until] of Object.entries(w.pacts)) {
    if (until > state.turn || !state.factions[fid]) continue;
    delete w.pacts[fid];
    news.push(`The pact between the Weave and ${state.factions[fid].name} has run out.`);
  }
  for (const fid of aiHouses(state)) {
    const f = state.factions[fid];
    if (weavePact(state, fid)) {
      f.credits += A.pactGift;
      continue;
    }
    const r = weaveRegard(state, fid);
    const willing = agendaOf(state, fid).id === 'stewards' || (w.touched[fid] ?? 0) >= 30 || r >= 70;
    if (r < A.pactAt || !willing || w.spores < A.pactCost) continue;
    w.spores -= A.pactCost;
    w.pacts[fid] = state.turn + A.pactYears * 4;
    news.push(`${f.name} has sworn a pact with the Weave: it will not cut the forest, and the forest feeds it.`);
    chronicle(state, `${f.name} swore a pact with the Weave.`);
  }
}

/** Houses it hates answer as their heads would: the peaceable and the stewards make offerings; the warlike burn (see houseCuts). */
function offerings(state: GameState, news: string[]) {
  for (const fid of aiHouses(state)) {
    const f = state.factions[fid];
    if (weaveRegard(state, fid) > A.stormAt || f.credits < A.offeringAbove) continue;
    if (agendaOf(state, fid).id !== 'stewards' && aggression(state, fid) >= A.offeringAggression) continue;
    f.credits -= A.offeringCost;
    shiftRegard(state, fid, A.offeringGain);
    if (sees(state, f.capital, state.playerId)) news.push(`${f.name} made offerings at the forest's edge to calm the Weave.`);
  }
}

/** The house it hates most, if it hates any enough. */
function mostHated(state: GameState, below: number, ok: (fid: string) => boolean = () => true): string | undefined {
  return allHouses(state)
    .filter((fid) => weaveRegard(state, fid) <= below && ok(fid))
    .sort((a, b) => weaveRegard(state, a) - weaveRegard(state, b))[0];
}

function growOrgan(state: GameState, i: number, id: BuildingId) {
  const t = state.tiles[i];
  t.building = id;
  t.tier = 'manual';
  t.stock = {};
  state.weave.biomass -= BUILDINGS[id].cost;
}

function overgrowth(state: GameState, rand: () => number, news: string[]) {
  const w = state.weave;
  const enemy = mostHated(state, A.overgrowAt, (fid) => !weavePact(state, fid) && overgrowTargets(state, fid).length > 0);
  if (!enemy) return;
  const targets = overgrowTargets(state, enemy);
  let target = pick(targets, (i) => overgrowStrength(state, i) - holdingDefence(state, i), rand)!;
  // Too strong for its creatures: it grows a den at the holding's edge first.
  if (overgrowStrength(state, target) * 1.25 <= holdingDefence(state, target) || !dens(state, target)) {
    const spot = pick(
      organSpots(state).filter((s) => targets.some((t) => near(state, s, t, 1))),
      (s) => targets.filter((t) => near(state, s, t, A.denRadius)).length,
      rand,
    );
    if (spot !== undefined && w.biomass >= BUILDINGS.den.cost + A.overgrowCost) {
      growOrgan(state, spot, 'den');
      if (enemy === state.playerId || sees(state, spot, state.playerId)) news.push('Something is growing in the forest at the edge of ' + (enemy === state.playerId ? 'your land' : `${state.factions[enemy].name}'s land`) + ': a creature den.');
      target = pick(targets, (i) => overgrowStrength(state, i) - holdingDefence(state, i), rand)!;
    }
  }
  if (w.biomass < A.overgrowCost) return;
  w.biomass -= A.overgrowCost;
  const t = state.tiles[target];
  const f = state.factions[enemy];
  const what = BUILDINGS[t.building!].name.toLowerCase();
  const mine = enemy === state.playerId;
  if (overgrowStrength(state, target) * (0.75 + rand() * 0.5) > holdingDefence(state, target)) {
    t.building = null;
    t.tier = 'manual';
    t.stock = {};
    t.road = null;
    delete t.paused;
    t.owner = null;
    t.terrain = 'forest';
    f.credits -= loss(f.credits, A.overgrowWealth);
    f.army.troops = Math.max(0, f.army.troops - 1);
    if (mine) {
      news.push(`The Weave's roots and creatures overgrew your ${what}. The hex is forest again.`);
      chronicle(state, `The Weave overgrew a ${what} of your house.`);
    } else {
      if (sees(state, target, state.playerId)) news.push(`The Weave overgrew ${f.name}'s ${what}.`);
      chronicle(state, `The Weave overgrew a ${what} of ${f.name}.`);
    }
  } else {
    f.army.troops = Math.max(0, f.army.troops - 1);
    if (mine) news.push(`The Weave's creatures came for your ${what}; your troops beat them back, losing one of their own.`);
    else if (sees(state, target, state.playerId)) news.push(`${f.name} beat back the Weave's creatures at its ${what}.`);
  }
}

function storm(state: GameState, news: string[], spared?: string): string | undefined {
  const w = state.weave;
  const enemy = mostHated(state, A.stormAt, (fid) => !weavePact(state, fid) && fid !== spared);
  if (!enemy || w.spores < A.stormCost) return undefined;
  w.spores -= A.stormCost;
  const f = state.factions[enemy];
  f.credits -= loss(f.credits, A.stormWealth);
  f.army.troops = Math.floor(f.army.troops * (1 - A.stormTroops));
  if (enemy === state.playerId) {
    state.spores.colony = Math.min(100, state.spores.colony + A.stormExposure);
    news.push(`A spore storm rolled out of the forest over your land: work stopped, troops fell sick, and everyone breathed the spores (exposure +${A.stormExposure}).`);
  } else if (sees(state, f.capital, state.playerId)) news.push(`A spore storm rolled out of the forest over ${f.name}'s land.`);
  return enemy;
}

function whispers(state: GameState, news: string[]) {
  const w = state.weave;
  const friends = allHouses(state)
    .filter((fid) => weaveRegard(state, fid) >= A.whisperAt)
    .sort((a, b) => weaveRegard(state, b) - weaveRegard(state, a))
    .slice(0, 2);
  for (const fid of friends) {
    if (w.spores < A.whisperCost) return;
    w.spores -= A.whisperCost;
    if (fid === state.playerId) {
      state.spores.colony = Math.min(100, state.spores.colony + A.whisperExposure);
      const feelings = aiHouses(state)
        .filter((o) => Math.abs(weaveRegard(state, o)) >= 25)
        .map((o) => `${weaveMood(weaveRegard(state, o))} toward ${state.factions[o].name}`);
      news.push(`The forest whispers to your colonists in their sleep.${feelings.length ? ` It is ${feelings.join(', ')}.` : ''}`);
    } else {
      state.factions[fid].credits += A.whisperGift;
      w.touched[fid] = clamp((w.touched[fid] ?? 0) + A.whisperTouched, 0, 100);
    }
  }
}

function growOrgans(state: GameState, rand: () => number) {
  const w = state.weave;
  const have = organs(state);
  if (have.length >= organCap(state)) return;
  const towers = organs(state, 'spore_tower').length;
  const digesters = organs(state, 'digester').length;
  const id: BuildingId = towers <= digesters ? 'spore_tower' : 'digester';
  if (w.biomass < BUILDINGS[id].cost + A.reserve) return;
  const spots = organSpots(state);
  const seats = allHouses(state).flatMap((fid) => holdings(state, fid).map((h) => h.index));
  const spot =
    id === 'spore_tower'
      ? // Where its spores reach the most holdings, of houses it loves or hates alike.
        pick(spots, (s) => seats.filter((h) => near(state, s, h, A.towerRadius)).length - (organs(state).some((o) => near(state, o, s, 1)) ? 2 : 0), rand)
      : // Deep in the forest, away from everyone.
        pick(spots, (s) => neighbors(s, state.width, state.height).filter((n) => isForest(state, n)).length - seats.filter((h) => near(state, s, h, 3)).length, rand);
  if (spot !== undefined) growOrgan(state, spot, id);
}

function growForest(state: GameState, rand: () => number, news: string[]) {
  const w = state.weave;
  const claimed = new Set(state.tiles.flatMap((t, i) => (t.owner || t.building || t.road ? [i] : [])));
  let grown = 0;
  while (grown < A.growMax && w.biomass >= A.growCost + A.reserve) {
    const open = state.tiles.flatMap((t, i) => {
      if (t.terrain !== 'plains' || claimed.has(i) || village(state, i)) return [];
      const around = neighbors(i, state.width, state.height);
      if (around.some((n) => claimed.has(n))) return [];
      return around.some((n) => isForest(state, n)) ? [i] : [];
    });
    const i = pick(open, (x) => neighbors(x, state.width, state.height).filter((n) => isForest(state, n)).length, rand);
    if (i === undefined) break;
    state.tiles[i].terrain = 'forest';
    w.biomass -= A.growCost;
    grown++;
  }
  if (grown) news.push(`The Weave grew its forest into ${grown === 1 ? 'a hex' : `${grown} hexes`} of open land.`);
}

/** When it has something to say and you have a voice that hears it, it calls you to communion. */
function callYou(state: GameState) {
  const w = state.weave;
  if (state.turn - w.calledTurn < A.callEvery || canCommune(state)) return;
  const warm = w.attitude >= WEAVE.friendlyAt && !pactActive(state);
  const angry = w.attitude <= WEAVE.hostileAt && forestNeighbours(state).length > 0;
  if (!warm && !angry) return;
  w.calledTurn = state.turn;
  communionCard(
    state,
    warm ? 'The Weave reaches for your house: it wants something from you, and has something to give.' : 'The Weave reaches for your house in anger. It wants your buildings gone from its edge.',
  );
}

/** Its year: income, then its moves. */
function weaveYear(state: GameState, rand: () => number, news: string[]) {
  const w = state.weave;
  const got = weaveIncome(state);
  w.biomass += got.biomass;
  w.spores = Math.min(A.sporesCap, w.spores + got.spores);
  touchedYear(state);
  offerings(state, news);
  pacts(state, news);
  callYou(state);
  // A young Weave grows its first organs before it fights.
  if (organs(state).length < A.organsBase) growOrgans(state, rand);
  overgrowth(state, rand, news);
  if (w.biomass >= A.secondOvergrow) overgrowth(state, rand, news);
  const struck = storm(state, news);
  if (struck && w.spores >= A.secondStorm) storm(state, news, struck);
  whispers(state, news);
  growOrgans(state, rand);
  growForest(state, rand, news);
}

/**
 * One season with the Weave as a player: it weighs every house's harm, the
 * computer's houses cut into the forest when they run out of land, and once a
 * year, each spring, it takes its turn. Returns news lines for your report.
 */
export function weaveAISeason(state: GameState, rand: () => number): string[] {
  const news: string[] = [];
  if (weaveDead(state) || player(state).kind === 'weave') return news;
  for (const fid of aiHouses(state)) {
    regardSeason(state, fid);
    houseCuts(state, fid, rand, news);
  }
  if (state.turn % 4 === 0) weaveYear(state, rand, news);
  return news;
}
