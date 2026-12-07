import { founders, houseIdOf } from './houses';
import type { StartingMember } from '../data/dynasty';
import type { HouseDef } from '../data/houses';
import { PLANET_NAMES } from '../data/planets';
import { lookAll } from './fog';
import { WEAVE_PLAY } from '../data/weavePlay';
import { claimStart } from './land';
import { placeDeposits } from './deposits';
import { setupWeave } from './weavePlay';
import { newWeave } from './weave';
import { defaultLaws } from '../data/laws';
import { POLITICS } from '../data/politics';
import { newRivals } from './rivals';
import { refreshSeekers } from './court';
import { newFaction } from './factions';
import { newClans } from './clans';
import { newMystery } from './mystery';
import { newFamily, randomFamily } from './dynasty';
import { chronicle, fullName, head } from './family';
import { rngNext, stateRand } from './rng';
import { CONFIG } from '../data/config';
import { MAP } from '../data/map';
import { FACTIONS } from '../data/factions';
import type { TerrainId } from '../data/terrain';
import { distance, neighbors, toCoord, toIndex } from './hex';
import { newHouses } from './contracts';
import { newMarket, startingOrders } from './market';
import { createRng } from './rng';
import { SAVE_VERSION, type GameState, type Tile } from './state';

/** Smooth value noise: random values on a coarse lattice, blended between. */
function valueNoise(rng: () => number, width: number, height: number, cell: number): number[] {
  const gw = Math.ceil(width / cell) + 2;
  const gh = Math.ceil(height / cell) + 2;
  const grid = Array.from({ length: gw * gh }, () => rng());
  const smooth = (t: number) => t * t * (3 - 2 * t);
  const out: number[] = [];
  for (let row = 0; row < height; row++) {
    for (let col = 0; col < width; col++) {
      const x = (col + 0.5 * (row & 1)) / cell;
      const y = (row * 0.866) / cell;
      const x0 = Math.floor(x);
      const y0 = Math.floor(y);
      const tx = smooth(x - x0);
      const ty = smooth(y - y0);
      const g = (gx: number, gy: number) => grid[gy * gw + gx];
      const top = g(x0, y0) * (1 - tx) + g(x0 + 1, y0) * tx;
      const bottom = g(x0, y0 + 1) * (1 - tx) + g(x0 + 1, y0 + 1) * tx;
      out.push(top * (1 - ty) + bottom * ty);
    }
  }
  return out;
}

/** Blends two noise fields of different grain. */
function layered(rng: () => number, width: number, height: number, coarse: number, fine: number, mix = 0.65): number[] {
  const a = valueNoise(rng, width, height, coarse);
  const b = valueNoise(rng, width, height, fine);
  return a.map((v, i) => v * mix + b[i] * (1 - mix));
}

/**
 * Lays out the planet: cold poles of ice and tundra, high ground and rock
 * where the land rises, volcanic ground at hot spots, marsh in wet lowlands,
 * dust flats where it is dry, and old craters scattered across it all.
 */
export function generateTerrain(seed: number, width: number, height: number): TerrainId[] {
  const rng = createRng(seed);
  const T = MAP.terrain;
  const scale = Math.max(1, Math.min(width, height) / 14);
  const elev = layered(rng, width, height, 5 * scale, 2);
  const moist = layered(rng, width, height, 4 * scale, 2);
  const heat = valueNoise(rng, width, height, 2 * scale);
  const iceNoise = valueNoise(rng, width, height, 3);
  const out = elev.map((e, i): TerrainId => {
    const { row } = toCoord(i, width);
    // Ice gathers near the top and bottom edges, like polar caps.
    const edge = Math.abs(row - (height - 1) / 2) / ((height - 1) / 2);
    const cold = edge * 0.75 + iceNoise[i] * 0.45;
    if (cold > T.ice) return 'ice';
    if (e > T.rock) return 'rock';
    if (heat[i] > T.volcanic && e > T.volcanicElevation) return 'volcanic';
    if (cold > T.tundra) return 'tundra';
    if (e > T.highlands) return 'highlands';
    if (moist[i] > T.marsh && e < T.marshElevation) return 'marsh';
    if (moist[i] < T.dust) return 'dust';
    return 'plains';
  });
  // Craters: round scars, each a hex and some of its neighbours.
  const craters = Math.round((width * height) / T.hexesPerCrater);
  for (let k = 0; k < craters; k++) {
    const at = Math.floor(rng() * out.length);
    if (out[at] === 'ice') continue;
    out[at] = 'crater';
    for (const n of neighbors(at, width, height)) if (out[n] !== 'ice' && rng() < T.craterSpread) out[n] = 'crater';
  }
  return out;
}

/** Picks a plains hex near the center and makes sure rock and ice are close by. */
function placeLanding(terrain: TerrainId[], width: number, height: number): number {
  const center = { col: Math.floor(width / 2), row: Math.floor(height / 2) };
  const countNear = (at: number, t: TerrainId, radius: number) =>
    terrain.filter((t2, j) => t2 === t && distance(toCoord(at, width), toCoord(j, width)) <= radius).length;
  let best = -1;
  let bestScore = Infinity;
  terrain.forEach((t, i) => {
    if (t !== 'plains') return;
    let score = distance(toCoord(i, width), center) * 2;
    for (const need of CONFIG.landingNear) score -= Math.min(countNear(i, need.terrain, need.radius), need.min);
    if (score < bestScore) {
      bestScore = score;
      best = i;
    }
  });
  if (best < 0) {
    best = toIndex(center, width);
    terrain[best] = 'plains';
  }
  prepareLanding(terrain, best, width, height, () => false);
  return best;
}

/**
 * Makes a landing site fit to land on, the same for every house: its
 * neighbours buildable plains, and rock and ice within reach, at distance 2
 * or more so there's room to build. Plains are turned first, then other open
 * ground. Hexes for which `keep` says so are left alone.
 */
export function prepareLanding(terrain: TerrainId[], at: number, width: number, height: number, keep: (i: number) => boolean) {
  for (const n of neighbors(at, width, height)) if (!keep(n)) terrain[n] = 'plains';
  const landing = toCoord(at, width);
  const needed = CONFIG.landingNear.map((n) => n.terrain as TerrainId);
  for (const need of CONFIG.landingNear) {
    const near = (j: number) => distance(landing, toCoord(j, width));
    let count = terrain.filter((t, j) => t === need.terrain && near(j) <= need.radius).length;
    for (const open of [(t: TerrainId) => t === 'plains', (t: TerrainId) => t !== 'forest' && !needed.includes(t)]) {
      for (let d = 2; d <= need.radius && count < need.min; d++) {
        for (let j = 0; j < terrain.length && count < need.min; j++) {
          if (open(terrain[j]) && terrain[j] !== need.terrain && near(j) === d && !keep(j)) {
            terrain[j] = need.terrain;
            count++;
          }
        }
      }
    }
  }
}

/** A name for the planet, from the seed alone so the rest of the map is untouched. */
export function planetName(seed: number): string {
  let r = (seed ^ 0x9a1e) >>> 0;
  const pick = <T>(list: T[]): T => {
    const [v, next] = rngNext(r);
    r = next;
    return list[Math.floor(v * list.length)];
  };
  return pick(PLANET_NAMES.first) + pick(PLANET_NAMES.middle) + pick(PLANET_NAMES.last);
}

/** Choices for a new campaign beyond its seed. */
export interface Setup {
  /** A fixed founding family instead of a random one (tests use this). */
  family?: StartingMember[];
  /** Fixed houses instead of the seed's: your family name and the rivals. */
  player?: string;
  rivals?: HouseDef[];
}

/**
 * A new campaign, all of it from the seed: the planet, your house's name and
 * family, the rival houses and where everyone lands.
 */
export function newGame(seed: number, factionId = 'house', setup: Setup = {}): GameState {
  const faction = FACTIONS[factionId];
  const drawn = founders(seed);
  const houses = { player: setup.player ?? drawn.player, rivals: setup.rivals ?? drawn.rivals };
  const { mapWidth: width, mapHeight: height } = CONFIG;
  const terrain = generateTerrain(seed, width, height);
  const landingSite = placeLanding(terrain, width, height);
  const tiles: Tile[] = terrain.map((t) => ({
    terrain: t,
    building: null,
    tier: 'manual',
    road: null,
    owner: null,
    stock: {},
  }));
  const start = [landingSite, ...neighbors(landingSite, width, height)];
  const playerId = faction.kind === 'weave' ? 'weave' : houseIdOf(houses.player);
  faction.startingBuildings.forEach((b, k) => {
    if (start[k] === undefined) return;
    tiles[start[k]].building = b;
    tiles[start[k]].owner = playerId;
  });
  tiles[landingSite].stock = { ...faction.startingStock };
  const name = faction.kind === 'weave' ? faction.name : `House ${houses.player}`;
  const you = newFaction(playerId, faction.kind, name, faction.kind === 'weave' ? '#3fd0c9' : '#ffb347', false, landingSite);
  you.credits = faction.startingCredits;
  you.population = faction.startingPopulation;
  you.influence = POLITICS.startingInfluence;
  if (faction.kind !== 'weave') you.orders = startingOrders();
  const state: GameState = {
    version: SAVE_VERSION,
    seed,
    rngState: seed ^ 0x9e3779b9,
    playerId,
    factions: { [playerId]: you },
    turn: 0,
    planets: [{ id: 'home', name: planetName(seed), width, height }],
    houseDefs: houses.rivals,
    market: newMarket(),
    houses: newHouses(houses.rivals),
    contracts: [],
    offers: [],
    nextContractId: 1,
    width,
    height,
    tiles,
    goalReachedTurn: null,
    characters: [],
    nextCharId: 1,
    events: [],
    nextEventId: 1,
    chronicle: [],
    gameOver: null,
    laws: defaultLaws(),
    proposal: null,
    claims: [],
    grievances: [],
    schemeTurn: {},
    wars: [],
    nextWarId: 1,
    deals: [],
    nextDealId: 1,
    offersMade: {},
    truces: {},
    federation: [],
    relations: {},
    weave: { attitude: 0, memory: 0, initialForests: 1, lastChange: 0, pactUntil: 0, communedTurn: -99, biomass: 0, spores: 0, regard: {}, pacts: {}, touched: {}, calledTurn: -99 },
    spores: { colony: 0, touched: 0, masks: false, familyMasks: false },
    clans: [],
    mystery: newMystery(),
    wild: [],
    threat: null,
    weaveLog: null,
  };
  const rand = stateRand(state);
  if (faction.kind === 'weave') {
    // The Weave held this land before the newcomers came down.
    newWeave(state, WEAVE_PLAY.forestThreshold);
    newRivals(state, rand);
    refreshSeekers(state, rand);
    newClans(state, rand);
    placeDeposits(state, Object.values(state.factions).map((f) => f.capital));
    setupWeave(state);
    lookAll(state);
    chronicle(state, 'Ships came down out of the sky, and strangers began to cut the forest.');
    return state;
  }
  newWeave(state);
  state.federation.push(playerId);
  claimStart(state, playerId);
  newFamily(state, rand, setup.family ?? randomFamily(rand, drawn.belief));
  newRivals(state, rand);
  refreshSeekers(state, rand);
  newClans(state, rand);
  placeDeposits(state, Object.values(state.factions).map((f) => f.capital));
  lookAll(state);
  chronicle(state, `${fullName(state, head(state)!)} brought the house down to the surface of ${state.planets[0].name}.`);
  return state;
}
