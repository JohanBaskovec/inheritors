import { WEAVE_PLAY } from '../data/weavePlay';
import { claimStart } from './land';
import { setupWeave } from './weavePlay';
import { newWeave } from './weave';
import { defaultLaws } from '../data/laws';
import { POLITICS } from '../data/politics';
import { newRivals } from './rivals';
import { newFaction } from './factions';
import { newClans } from './clans';
import { newMystery } from './mystery';
import { newFamily } from './dynasty';
import { chronicle, fullName, head } from './family';
import { stateRand } from './rng';
import { CONFIG } from '../data/config';
import { FACTIONS } from '../data/factions';
import type { TerrainId } from '../data/terrain';
import { distance, neighbors, toCoord, toIndex } from './hex';
import { newHouses } from './contracts';
import { newMarket } from './market';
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

export function generateTerrain(seed: number, width: number, height: number): TerrainId[] {
  const rng = createRng(seed);
  const rockCoarse = valueNoise(rng, width, height, 4);
  const rockFine = valueNoise(rng, width, height, 2);
  const iceNoise = valueNoise(rng, width, height, 3);
  return rockCoarse.map((rc, i) => {
    const { row } = toCoord(i, width);
    // Ice gathers near the top and bottom edges, like polar caps.
    const edge = Math.abs(row - (height - 1) / 2) / ((height - 1) / 2);
    if (edge * 0.75 + iceNoise[i] * 0.45 > 0.88) return 'ice';
    if (rc * 0.7 + rockFine[i] * 0.3 > 0.6) return 'rock';
    return 'plains';
  });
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
  // Keep the landing site's neighbours buildable plains.
  for (const n of neighbors(best, width, height)) terrain[n] = 'plains';
  // Guarantee nearby rock and ice, at distance 2 or more so there's room to build.
  const landing = toCoord(best, width);
  for (const need of CONFIG.landingNear) {
    let count = countNear(best, need.terrain, need.radius);
    for (let d = 2; d <= need.radius && count < need.min; d++) {
      for (let j = 0; j < terrain.length && count < need.min; j++) {
        if (terrain[j] === 'plains' && distance(landing, toCoord(j, width)) === d) {
          terrain[j] = need.terrain;
          count++;
        }
      }
    }
  }
  return best;
}

export function newGame(seed: number, factionId = 'house'): GameState {
  const faction = FACTIONS[factionId];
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
  const playerId = faction.kind === 'weave' ? 'weave' : 'varga';
  faction.startingBuildings.forEach((b, k) => {
    if (start[k] === undefined) return;
    tiles[start[k]].building = b;
    tiles[start[k]].owner = playerId;
  });
  tiles[landingSite].stock = { ...faction.startingStock };
  const you = newFaction(playerId, faction.kind, faction.name, faction.kind === 'weave' ? '#3fd0c9' : '#ffb347', false, landingSite);
  you.credits = faction.startingCredits;
  you.population = faction.startingPopulation;
  you.influence = POLITICS.startingInfluence;
  if (faction.kind !== 'weave') you.orders = { alloy: { mode: 'sell', amount: 0 } };
  const state: GameState = {
    version: SAVE_VERSION,
    seed,
    rngState: seed ^ 0x9e3779b9,
    playerId,
    factions: { [playerId]: you },
    turn: 0,
    market: newMarket(),
    houses: newHouses(),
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
    truces: {},
    weave: { attitude: 0, memory: 0, initialForests: 1, lastChange: 0, pactUntil: 0, communedTurn: -99 },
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
    newClans(state, rand);
    setupWeave(state);
    chronicle(state, 'Ships came down out of the sky, and strangers began to cut the forest.');
    return state;
  }
  newWeave(state);
  claimStart(state, playerId);
  newFamily(state, rand);
  newRivals(state, rand);
  newClans(state, rand);
  chronicle(state, `${fullName(state, head(state)!)} brought the house down to the surface.`);
  return state;
}
