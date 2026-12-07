import { houseDef, houseDefs } from './houses';
import { holdings, player, rivalHouses } from './factions';
import { releaseIfEmpty } from './land';
import { BUILDINGS, type BuildingId } from '../data/buildings';
import { FACTIONS } from '../data/factions';

import { POLITICS } from '../data/politics';
import { WEAVE_PLAY as W } from '../data/weavePlay';
import { build, type ActionResult } from './actions';
import { yearlyDeathChance } from './dynasty';
import { ageOf, charById, chronicle } from './family';
import { distance, neighbors, toCoord } from './hex';
import { killRivalHead, rival } from './rivals';
import { aggression } from './temper';
import { stateRand } from './rng';
import type { Faction, GameState } from './state';
import { aiMoves, place, wants } from './ai';
import { blankReport, houseSeasons } from './economy';

const P = POLITICS.rivals;
const fail = (error: string): ActionResult => ({ ok: false, error });
const clamp = (n: number, lo: number, hi: number) => Math.max(lo, Math.min(hi, n));

export const isWeave = (state: GameState) => FACTIONS[player(state).kind]?.kind === 'weave';

/** A Weave turn is a year: four seasons. */
export const SEASONS_PER_TURN = 4;
export const yearsPlayed = (state: GameState) => Math.floor(state.turn / SEASONS_PER_TURN);

export function houseName(state: GameState, id: string) {
  return houseDef(state, id)?.name ?? id;
}

/** The newcomers still on the planet. */
export function liveHouses(state: GameState): [string, Faction][] {
  return houseDefs(state).flatMap((h) => {
    const r = rival(state, h.id);
    return r && !r.fled ? [[h.id, r] as [string, Faction]] : [];
  });
}

/** Sets up the newcomers' side of a Weave campaign: the heart, and what the houses think. */
export function setupWeave(state: GameState) {
  // The heart lies deep in the largest forest, as far from the newcomers' landing as that allows.
  const land = toCoord(player(state).capital, state.width);
  const forest = (i: number) => state.tiles[i].terrain === 'forest';
  const seen = new Set<number>();
  let biggest: number[] = [];
  state.tiles.forEach((_, start) => {
    if (seen.has(start) || !forest(start)) return;
    const group = [start];
    seen.add(start);
    for (let k = 0; k < group.length; k++) {
      for (const n of neighbors(group[k], state.width, state.height)) {
        if (!seen.has(n) && forest(n)) {
          seen.add(n);
          group.push(n);
        }
      }
    }
    if (group.length > biggest.length) biggest = group;
  });
  const depth = (i: number) => {
    const c = toCoord(i, state.width);
    return state.tiles.filter((t, j) => t.terrain === 'forest' && distance(c, toCoord(j, state.width)) <= 2).length;
  };
  let heart = -1;
  let best = -1;
  for (const i of biggest) {
    if (state.tiles[i].owner || state.clans.some((c) => c.village === i)) continue;
    const score = depth(i) * 100 + distance(land, toCoord(i, state.width));
    if (score > best) [heart, best] = [i, score];
  }
  if (heart >= 0) {
    state.tiles[heart].building = 'heart';
    state.tiles[heart].owner = state.playerId;
    state.mystery.heart = heart;
  }
  player(state).credits = W.startBiomass;
  player(state).influence = W.startSpores;
  for (const r of rivalHouses(state)) Object.assign(r, { touched: 0, fear: 0, trust: 0, pact: false, absorbed: false, fled: false });
}

const isForest = (state: GameState, i: number) => state.tiles[i].terrain === 'forest';
const wildSet = (state: GameState) => new Set(state.wild);

/** Forest hexes joined to the heart through forest. */
export function core(state: GameState): Set<number> {
  const out = new Set<number>();
  const heart = state.mystery.heart;
  if (heart === null || !isForest(state, heart)) return out;
  const wild = wildSet(state);
  const queue = [heart];
  out.add(heart);
  while (queue.length) {
    const i = queue.pop()!;
    for (const n of neighbors(i, state.width, state.height)) {
      if (!out.has(n) && isForest(state, n) && !wild.has(n)) {
        out.add(n);
        queue.push(n);
      }
    }
  }
  return out;
}

/** Forest cut off from the heart (not counting lobes that broke away), as groups. */
export function lobes(state: GameState): number[][] {
  const joined = core(state);
  const wild = wildSet(state);
  const seen = new Set<number>();
  const groups: number[][] = [];
  state.tiles.forEach((_, start) => {
    if (seen.has(start) || joined.has(start) || wild.has(start) || !isForest(state, start)) return;
    const group = [start];
    seen.add(start);
    for (let k = 0; k < group.length; k++) {
      for (const n of neighbors(group[k], state.width, state.height)) {
        if (!seen.has(n) && !joined.has(n) && !wild.has(n) && isForest(state, n)) {
          seen.add(n);
          group.push(n);
        }
      }
    }
    groups.push(group);
  });
  return groups;
}

const organs = (state: GameState, id: BuildingId) => {
  const wild = wildSet(state);
  return state.tiles.flatMap((t, i) => (t.building === id && isForest(state, i) && !wild.has(i) ? [i] : []));
};

export function income(state: GameState): { biomass: number; spores: number } {
  const joined = core(state);
  const cut = lobes(state).reduce((sum, g) => sum + g.length, 0);
  const absorbed = liveHouses(state).filter(([, r]) => r.absorbed).length;
  const clans = state.clans.filter((c) => !c.gone).length;
  return {
    biomass: Math.floor(joined.size * W.biomassPerForest + cut * W.biomassPerLobeForest + organs(state, 'digester').length * W.biomassPerDigester),
    spores: W.sporesBase + organs(state, 'spore_tower').length * W.sporesPerTower + clans * W.sporesPerClan + absorbed * W.sporesPerAbsorbed,
  };
}

// --- Growth and organs -------------------------------------------------------

export function canGrow(state: GameState, index: number): string | null {
  const t = state.tiles[index];
  if (t.terrain !== 'plains') return 'The Weave grows only into open plains';
  if (t.building || t.road) return t.owner ? `Held by ${houseName(state, t.owner)}` : 'Something stands here';
  if (!neighbors(index, state.width, state.height).some((n) => isForest(state, n) && !state.wild.includes(n))) return 'Must touch your forest';
  if (player(state).credits < W.growCost) return `Costs ${W.growCost} biomass, you have ${player(state).credits}`;
  return null;
}

export function grow(state: GameState, index: number): ActionResult {
  const error = canGrow(state, index);
  if (error) return fail(error);
  const next = structuredClone(state);
  // Empty land a house has claimed is taken back too.
  next.tiles[index].owner = null;
  next.tiles[index].terrain = 'forest';
  player(next).credits -= W.growCost;
  return { ok: true, state: next };
}

export function canGrowOrgan(state: GameState, index: number, id: BuildingId): string | null {
  if (state.wild.includes(index)) return 'This lobe broke away; it no longer listens';
  const cost = BUILDINGS[id].cost;
  const t = state.tiles[index];
  if (t.terrain !== 'forest') return 'Organs grow only in your forest';
  if (t.building) return 'An organ already grows here';
  if (state.clans.some((c) => !c.gone && c.village === index)) return 'A Vael village stands here';
  if (player(state).credits < cost) return `Costs ${cost} biomass, you have ${player(state).credits}`;
  return null;
}

export function growOrgan(state: GameState, index: number, id: BuildingId): ActionResult {
  const error = canGrowOrgan(state, index, id);
  return error ? fail(error) : build(state, index, id);
}

// --- Against the newcomers ---------------------------------------------------

const dens = (state: GameState, index: number) => {
  const at = toCoord(index, state.width);
  return organs(state, 'den').filter((d) => distance(at, toCoord(d, state.width)) <= W.denRadius).length;
};

export function overgrowStrength(state: GameState, index: number): number {
  return W.overgrowBase + dens(state, index) * W.denStrength;
}

export function holdingDefence(state: GameState, index: number): number {
  const owner = state.tiles[index].owner;
  const r = owner ? rival(state, owner) : null;
  if (!r) return 0;
  const hall = state.tiles[index].building === 'hall';
  return Math.max(W.minDefence, Math.round(r.army.troops * (hall ? W.hallDefence : W.holdingDefence)));
}

export function heartDefence(state: GameState): number {
  const heart = state.mystery.heart;
  const clans = state.clans.filter((c) => !c.gone).length;
  return W.heartDefence + (heart === null ? 0 : dens(state, heart) * W.denStrength) + clans * W.heartPerClan;
}

/** Odds that an overgrowth succeeds, with luck from ×0.75 to ×1.25. */
export function overgrowOdds(state: GameState, index: number): number {
  const a = overgrowStrength(state, index);
  const d = holdingDefence(state, index);
  // a × (0.75 + 0.5u) > d  ⇔  u > (d / a − 0.75) / 0.5
  return Math.round(clamp(1 - (d / a - 0.75) / 0.5, 0, 1) * 100);
}

export function canOvergrow(state: GameState, index: number): string | null {
  const t = state.tiles[index];
  const r = t.owner ? rival(state, t.owner) : undefined;
  if (!r) return 'No holding here';
  if (r.absorbed || r.pact) return 'They live with you now';
  if (!neighbors(index, state.width, state.height).some((n) => isForest(state, n) && !state.wild.includes(n))) return 'Must touch your forest';
  if (player(state).credits < W.overgrowCost) return `Costs ${W.overgrowCost} biomass, you have ${player(state).credits}`;
  return null;
}

/** Sends grown creatures and roots against a holding at the forest's edge. */
export function overgrow(state: GameState, index: number): ActionResult {
  const error = canOvergrow(state, index);
  if (error) return fail(error);
  const next = structuredClone(state);
  const rand = stateRand(next);
  const owner = next.tiles[index].owner!;
  const r = rival(next, owner)!;
  player(next).credits -= W.overgrowCost;
  const won = overgrowStrength(next, index) * (0.75 + rand() * 0.5) > holdingDefence(next, index);
  if (won) {
    const tile = next.tiles[index];
    const wasHall = tile.building === 'hall';
    tile.owner = null;
    tile.building = null;
    tile.tier = 'manual';
    tile.stock = {};
    tile.terrain = 'forest';
    r.credits = Math.max(0, r.credits - W.overgrowWealth);
    r.fear = clamp((r.fear ?? 0) + W.overgrowFear, 0, 100);
    r.army.troops = Math.max(0, r.army.troops - 1);
    chronicle(next, `The Weave overgrew a ${wasHall ? 'hall' : 'holding'} of ${houseName(state, owner)}.`);
    if (wasHall && (r.fear ?? 0) >= W.fleeFear) abandon(next, owner);
    else if (wasHall) {
      // The house moves its seat to its next holding.
      const seat = holdings(next, owner)[0];
      if (seat) {
        next.tiles[seat.index].building = 'hall';
        r.capital = seat.index;
      }
    }
    settleFlight(next, owner);
  } else {
    r.fear = clamp((r.fear ?? 0) + 5, 0, 100);
    r.trust = clamp((r.trust ?? 0) - 5, -100, 100);
    chronicle(next, `${houseName(state, owner)} beat back the Weave's creatures.`);
  }
  next.weaveLog = [{ title: 'Overgrowth', lines: [won ? `Your roots and creatures took the holding from ${houseName(state, owner)}.` : `${houseName(state, owner)} beat back your creatures.`] }];
  return { ok: true, state: next };
}

/** A house gives up its holdings and leaves the surface. */
function abandon(state: GameState, id: string) {
  for (const t of state.tiles) {
    if (t.owner !== id) continue;
    t.building = null;
    t.tier = 'manual';
    t.stock = {};
    t.road = null;
    t.owner = null;
  }
}

function settleFlight(state: GameState, id: string): string | null {
  const r = rival(state, id)!;
  if (r.fled || holdings(state, id).length) return null;
  r.fled = true;
  r.army.troops = 0;
  const line = `${houseName(state, id)} has abandoned the planet's surface. Its people fled to the orbiting ships.`;
  chronicle(state, line);
  return line;
}

function houseAction(state: GameState, id: string, cost: number, check: (r: Faction) => string | null, change: (r: Faction) => void): ActionResult {
  const r = rival(state, id);
  if (!r || r.fled) return fail('That house is gone');
  const why = check(r);
  if (why) return fail(why);
  if (player(state).influence < cost) return fail(`Needs ${cost} spores, you have ${player(state).influence}`);
  const next = structuredClone(state);
  player(next).influence -= cost;
  change(rival(next, id)!);
  return { ok: true, state: next };
}

const notOurs = (r: Faction) => (r.absorbed ? 'Already part of you' : null);

export const storm = (state: GameState, id: string) =>
  houseAction(state, id, W.stormCost, notOurs, (r) => {
    r.credits = Math.max(0, r.credits - W.stormWealth);
    r.army.troops = Math.floor(r.army.troops * (1 - W.stormTroops));
    r.fear = clamp((r.fear ?? 0) + W.stormFear, 0, 100);
    r.touched = clamp((r.touched ?? 0) + W.stormTouched, 0, 100);
    r.trust = clamp((r.trust ?? 0) + W.stormTrust, -100, 100);
  });

export const whisper = (state: GameState, id: string) =>
  houseAction(state, id, W.whisperCost, notOurs, (r) => {
    r.trust = clamp((r.trust ?? 0) + W.whisperTrust, -100, 100);
    r.touched = clamp((r.touched ?? 0) + W.whisperTouched, 0, 100);
  });

export function pactBlocked(r: Faction): string | null {
  if (r.absorbed) return 'Already part of you';
  if (r.pact) return 'Already bound by a pact';
  if ((r.trust ?? 0) < W.pactTrust) return `They must trust you first (trust ${W.pactTrust}+, now ${Math.round(r.trust ?? 0)})`;
  return null;
}

export function offerPact(state: GameState, id: string): ActionResult {
  const result = houseAction(state, id, W.pactCost, pactBlocked, (r) => {
    r.pact = true;
  });
  if (result.ok) chronicle(result.state, `${houseName(state, id)} swore a pact with the Weave: it will not cut the forest again.`);
  return result;
}

// --- The year ----------------------------------------------------------------

const village = (state: GameState, i: number) => state.clans.some((c) => !c.gone && c.village === i);

/** Cuts or burns a forest hex: its organ dies, and creatures in nearby dens bite. */
function cutForest(state: GameState, i: number, r: Faction) {
  state.tiles[i].terrain = 'plains';
  const t = state.tiles[i];
  if (t.building && t.building !== 'heart') {
    t.building = null;
    t.tier = 'manual';
    releaseIfEmpty(state, i);
  }
  if (dens(state, i)) r.army.troops = Math.max(0, r.army.troops - W.denLosses);
  state.wild = state.wild.filter((w) => w !== i);
}

function mayClear(id: string, r: Faction): boolean {
  if (r.pact || r.absorbed) return false;
  if ((r.trust ?? 0) >= 40) return false;
  return id !== 'lindqvist' || (r.trust ?? 0) < 0;
}

/** Whether a house wants to build and finds no open land in reach for any of it. */
function landShort(state: GameState, id: string): boolean {
  const want = wants(state, id);
  return want.length > 0 && want.every((b) => place(state, id, b, { budget: Infinity, probe: true }) === null);
}

/**
 * The newcomers' four seasons: each house makes its moves and its colony
 * works, as houses do in the house campaign.
 */
function colonySeasons(next: GameState, rand: () => number) {
  for (let k = 0; k < SEASONS_PER_TURN; k++) {
    for (const [id] of liveHouses(next)) aiMoves(next, id);
    const houses = liveHouses(next);
    const reports = Object.fromEntries(houses.map(([id]) => [id, blankReport(next, id)]));
    const statuses = houseSeasons(next, houses.map(([id]) => id), rand, reports);
    for (const [id, f] of houses) {
      f.status = statuses[id];
      reports[id].creditsAfter = f.credits;
      f.builtThisTurn = [];
      f.lastReport = reports[id];
    }
  }
}

function houseYear(state: GameState, id: string, r: Faction, rand: () => number, log: string[]) {
  const name = houseName(state, id);
  // Its colony worked the four seasons already; here it pays its troops and recruits.
  r.credits -= r.army.troops * P.troopUpkeep * SEASONS_PER_TURN;
  const target = Math.round(P.startingTroops + aggression(state, id) * P.troopsPerAggression);
  if (r.army.troops < target && r.credits > P.recruitAbove) {
    const n = Math.min(6, target - r.army.troops);
    r.army.troops += n;
    r.credits -= n * P.troopCost;
  }
  if (r.credits < 0) {
    const n = Math.min(r.army.troops, Math.ceil(-r.credits / P.troopCost));
    r.army.troops -= n;
    r.credits += n * P.troopCost;
  }

  // Out of open land, a house that doesn't fear or respect the forest cuts into it to build.
  if (mayClear(id, r) && r.credits >= W.clearCost && rand() < W.expandChance && landShort(state, id)) {
    const edge = [...new Set(holdings(state, id).flatMap((h) => neighbors(h.index, state.width, state.height)))].filter(
      (i) => isForest(state, i) && !state.tiles[i].building && !state.tiles[i].owner && !village(state, i),
    );
    if (edge.length) {
      const i = edge[Math.floor(rand() * edge.length)];
      cutForest(state, i, r);
      state.tiles[i].owner = id;
      r.credits -= W.clearCost;
      log.push(`${name} cleared a forest hex to build.`);
    }
  }

  if (!r.pact && !r.absorbed) {
    // Burning.
    if ((id === 'demir' && (r.trust ?? 0) < 20) || ((r.fear ?? 0) >= 60 && (r.trust ?? 0) < 0)) {
      const edge = [...new Set(holdings(state, id).flatMap((h) => neighbors(h.index, state.width, state.height)))].filter(
        (i) => isForest(state, i) && state.tiles[i].building !== 'heart' && !village(state, i),
      );
      if (edge.length) {
        cutForest(state, edge[Math.floor(rand() * edge.length)], r);
        log.push(`${name} burned the forest at its edge.`);
      }
    }
    // Pollution.
    for (const h of holdings(state, id)) {
      if ((h.kind !== 'mine' && h.kind !== 'smelter') || rand() >= W.pollutionChance) continue;
      const edge = neighbors(h.index, state.width, state.height).filter((i) => isForest(state, i) && !state.tiles[i].building && !village(state, i));
      if (!edge.length) continue;
      const i = edge[Math.floor(rand() * edge.length)];
      state.tiles[i].terrain = 'plains';
      state.wild = state.wild.filter((w) => w !== i);
      log.push(`Runoff from ${name}'s ${BUILDINGS[h.kind].name.toLowerCase()} killed a forest hex.`);
      break;
    }
  }

  // Marching on the heart.
  if (state.threat?.houseId === id && state.turn >= state.threat.turn) {
    state.threat = null;
    const attack = r.army.troops * (0.75 + rand() * 0.5);
    if (attack > heartDefence(state)) {
      state.gameOver = { turn: state.turn, reason: `${name} reached the heart of the Weave and burned it. The forests are dying.` };
      chronicle(state, `${name} burned the heart of the Weave.`);
      log.push(`${name} burned your heart.`);
      return;
    }
    r.army.troops = Math.floor(r.army.troops / 2);
    r.fear = clamp((r.fear ?? 0) + W.marchFailFear, 0, 100);
    log.push(`${name}'s march on the heart broke against your creatures. Half its troops are lost.`);
    chronicle(state, `${name} marched on the heart of the Weave and was driven back.`);
  } else if (!state.threat && !r.pact && !r.absorbed && r.army.troops >= W.marchTroops && yearsPlayed(state) >= W.marchFromYear) {
    const angry = (r.fear ?? 0) >= W.marchFear || (id === 'demir' && (r.trust ?? 0) < W.militaristTrust);
    if (angry && rand() < 0.5) {
      state.threat = { houseId: id, turn: state.turn + SEASONS_PER_TURN };
      log.push(`${name} is marching on your heart with ${r.army.troops} troops. They arrive next year; your heart's defence is ${heartDefence(state)}.`);
    }
  }

  r.fear = clamp((r.fear ?? 0) - W.fearDecay, 0, 100);
  if (!r.pact) r.trust = (r.trust ?? 0) > 0 ? Math.max(0, (r.trust ?? 0) - W.trustDrift) : Math.min(0, (r.trust ?? 0) + W.trustDrift);

  // Heads age and die, four seasons at a time.
  const lead = charById(state, r.headId);
  if (lead && rand() < yearlyDeathChance(lead, ageOf(lead, state.turn))) log.push(killRivalHead(state, id, rand));
}

/** How the newcomers' colonists breathe the spores this year. */
function touchedYear(state: GameState, log: string[]) {
  const towers = organs(state, 'spore_tower');
  for (const [id, r] of liveHouses(state)) {
    if (r.absorbed) continue;
    const near = Math.min(
      W.towersPerHouse,
      towers.filter((t) => {
        const at = toCoord(t, state.width);
        return holdings(state, id).some((h) => distance(at, toCoord(h.index, state.width)) <= W.towerRadius);
      }).length,
    );
    let gain = near * W.towerTouched;
    if (holdings(state, id).some((h) => neighbors(h.index, state.width, state.height).some((n) => isForest(state, n)))) gain += W.edgeTouched;
    if (id === W.filteredHouse) gain *= W.filterShare;
    r.fear = clamp((r.fear ?? 0) + near * W.towerFear, 0, 100);
    r.touched = clamp(Math.round(((r.touched ?? 0) + gain - W.touchedDecay) * 10) / 10, 0, 100);
    if (r.touched >= W.absorbedAt) {
      r.absorbed = true;
      r.pact = false;
      log.push(`${houseName(state, id)} is Touched, every one of them. It belongs to the Weave now.`);
      chronicle(state, `${houseName(state, id)} was absorbed into the Weave.`);
    }
  }
}

/** Lobes cut off from the heart may break away; broken lobes rejoin once the forest reaches them again. */
function lobeYear(state: GameState, rand: () => number, log: string[]) {
  state.wild = state.wild.filter((i) => isForest(state, i));
  // Rejoining: wild forest touching the heart's forest comes back, spreading through the lobe.
  let joined = core(state);
  let changed = true;
  while (changed) {
    changed = false;
    for (const i of [...state.wild]) {
      if (neighbors(i, state.width, state.height).some((n) => joined.has(n))) {
        state.wild = state.wild.filter((w) => w !== i);
        joined = core(state);
        changed = true;
      }
    }
    if (changed) log.push('A lobe that broke away has rejoined you.');
  }
  for (const group of lobes(state)) {
    if (group.length < W.lobeBreakSize || group.some((i) => state.tiles[i].building === 'spore_tower')) continue;
    if (rand() < W.lobeBreakChance) {
      state.wild.push(...group);
      log.push(`A lobe of ${group.length} forest hexes, cut off from your heart, has grown its own will and broken away.`);
      chronicle(state, 'A lobe of the Weave broke away.');
    }
  }
}

export function answered(state: GameState) {
  const houses = rivalHouses(state);
  return {
    fled: houses.filter((r) => r.fled).length,
    absorbed: houses.filter((r) => !r.fled && r.absorbed).length,
    pacts: houses.filter((r) => !r.fled && !r.absorbed && r.pact).length,
    total: houses.length,
  };
}

function outcome(state: GameState, log: string[]) {
  const forest = state.tiles.filter((t) => t.terrain === 'forest').length;
  if (forest < state.weave.initialForests * W.loseForestShare) {
    state.gameOver = { turn: state.turn, reason: 'The newcomers have cut down almost all of the forest. The Weave is dying.' };
    return;
  }
  if (state.goalReachedTurn !== null || state.mystery.ending) return;
  const a = answered(state);
  if (a.fled + a.absorbed + a.pacts >= a.total) {
    state.goalReachedTurn = state.turn;
    const how = a.absorbed >= a.fled && a.absorbed >= a.pacts ? 'absorbed' : a.fled >= a.pacts ? 'driven off' : 'bound by pacts';
    const text = `Every house is answered: ${a.fled} driven off, ${a.absorbed} absorbed, ${a.pacts} bound by pacts. Mostly ${how}, the newcomers will never again threaten the Weave.`;
    state.mystery.ending = 'answered';
    chronicle(state, text);
    log.push(text);
    state.events.push({ id: state.nextEventId++, defId: 'weave_end', title: 'The newcomers are answered', text, subjectId: null, choices: [{ label: 'Go on growing', effects: [{ kind: 'note', text: 'The campaign goes on' }] }] });
  } else if (yearsPlayed(state) >= W.years) {
    state.mystery.ending = 'endured';
    const text = `${W.years} years have passed and the heart still beats. The Weave has endured the newcomers, though they are still here.`;
    chronicle(state, text);
    log.push(text);
    state.events.push({ id: state.nextEventId++, defId: 'weave_end', title: 'The Weave endures', text, subjectId: null, choices: [{ label: 'Go on growing', effects: [{ kind: 'note', text: 'The campaign goes on' }] }] });
  }
}

/** One Weave turn: a year for the Weave, four seasons for the newcomers. */
export function endWeaveTurn(state: GameState): GameState {
  const next = structuredClone(state);
  if (next.gameOver) return next;
  const rand = stateRand(next);
  const body: string[] = [];
  const houses: string[] = [];
  const touched: string[] = [];

  const got = income(next);
  player(next).credits += got.biomass;
  player(next).influence = Math.min(W.sporesCap, player(next).influence + got.spores);
  body.push(`You grew ${got.biomass} biomass and ${got.spores} spores.`);

  colonySeasons(next, rand);
  next.turn += SEASONS_PER_TURN;
  touchedYear(next, touched);
  for (const [id, r] of liveHouses(next)) {
    houseYear(next, id, r, rand, houses);
    if (next.gameOver) break;
  }
  lobeYear(next, rand, body);
  for (const [id] of liveHouses(next)) {
    const line = settleFlight(next, id);
    if (line) houses.push(line);
  }
  if (!next.gameOver) outcome(next, body);
  const forest = next.tiles.filter((t) => t.terrain === 'forest').length;
  body.push(`Your forest covers ${forest} hexes (${Math.round((100 * forest) / Math.max(1, next.weave.initialForests))}% of where you began).`);
  next.weaveLog = [
    { title: 'The Weave', lines: body },
    { title: 'Spores among the newcomers', lines: touched },
    { title: 'The newcomers', lines: houses },
  ];
  return next;
}
