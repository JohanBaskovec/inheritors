import { player } from './factions';
import { ORGANS, WEAVE } from '../data/weave';
import type { ActionResult } from './actions';
import { chronicle } from './family';
import { breakPact } from './spores';
import { clansHearClearing, villageBlock } from './clans';
import { weaveDead } from './mystery';
import { distance, neighbors, toCoord } from './hex';
import { createRng } from './rng';
import { recipeAt } from './recipe';
import type { GameState } from './state';

/** Smooth noise for where forests grow, the same for a seed every time. */
function forestNoise(seed: number, width: number, height: number): number[] {
  const rng = createRng((seed ^ 0x5eed5eed) >>> 0);
  const cell = 3;
  const gw = Math.ceil(width / cell) + 2;
  const grid = Array.from({ length: gw * (Math.ceil(height / cell) + 2) }, () => rng());
  const smooth = (t: number) => t * t * (3 - 2 * t);
  const out: number[] = [];
  for (let row = 0; row < height; row++) {
    for (let col = 0; col < width; col++) {
      const x = (col + 0.5 * (row & 1)) / cell;
      const y = (row * 0.866) / cell;
      const [x0, y0] = [Math.floor(x), Math.floor(y)];
      const [tx, ty] = [smooth(x - x0), smooth(y - y0)];
      const g = (a: number, b: number) => grid[b * gw + a];
      const top = g(x0, y0) * (1 - tx) + g(x0 + 1, y0) * tx;
      const bottom = g(x0, y0 + 1) * (1 - tx) + g(x0 + 1, y0 + 1) * tx;
      out.push(top * (1 - ty) + bottom * ty);
    }
  }
  return out;
}

/**
 * Grows the Weave's forests on open plains, away from the landing site and
 * anything already built or held. Returns how many hexes became forest.
 */
export function plantForests(state: GameState, threshold = WEAVE.forestThreshold): number {
  const { width, height } = state;
  const noise = forestNoise(state.seed, width, height);
  const coord = (i: number) => toCoord(i, width);
  const built = state.tiles.flatMap((t, i) => (t.building || t.road || t.owner ? [i] : []));
  let count = 0;
  state.tiles.forEach((t, i) => {
    if (t.terrain !== 'plains' || t.building || t.road || t.owner || noise[i] <= threshold) return;
    if (distance(coord(i), coord(player(state).capital)) < WEAVE.forestClearOfLanding) return;
    if (built.some((b) => distance(coord(i), coord(b)) < 2)) return;
    t.terrain = 'forest';
    count++;
  });
  return count;
}

export function newWeave(state: GameState, threshold?: number) {
  state.weave = { attitude: 0, memory: 0, initialForests: plantForests(state, threshold), lastChange: 0, pactUntil: 0, communedTurn: -99, biomass: 0, spores: 0, regard: {}, pacts: {}, touched: {}, calledTurn: -99 };
}

export function forestCount(state: GameState): number {
  return state.tiles.filter((t) => t.terrain === 'forest').length;
}

/** 0 to 100: how much of its forest the Weave still has. */
export function weaveHealth(state: GameState): number {
  if (state.weave.initialForests <= 0) return 100;
  return Math.min(100, Math.round((100 * forestCount(state)) / state.weave.initialForests));
}

function hurt(state: GameState, amount: number) {
  state.weave.attitude = Math.max(-100, state.weave.attitude - amount);
  state.weave.memory += amount;
}

/** Buildings that hurt the Weave by standing next to its forest. */
export function forestNeighbours(state: GameState): number[] {
  return state.tiles.flatMap((t, i) => {
    if (!t.building || t.owner !== state.playerId || WEAVE.gentle.includes(t.building)) return [];
    return neighbors(i, state.width, state.height).some((n) => state.tiles[n].terrain === 'forest') ? [i] : [];
  });
}

export function canClear(state: GameState, index: number, burn: boolean): string | null {
  const t = state.tiles[index];
  if (t.terrain !== 'forest') return 'Not forest';
  if (t.building && !ORGANS.includes(t.building)) return 'Remove the building first';
  const village = villageBlock(state, index);
  if (village) return village;
  if (state.mystery?.heart === index && !state.mystery.ending) return 'The heart of the Weave is not cut down with axes';
  const cost = burn ? WEAVE.burnCost : WEAVE.clearCost;
  if (player(state).credits < cost) return `Costs ${cost} credits, you have ${player(state).credits}`;
  return null;
}

/** Cuts (or burns, cheaper and crueller) a forest hex down to plains. */
export function clearForest(state: GameState, index: number, burn: boolean): ActionResult {
  const error = canClear(state, index, burn);
  if (error) return { ok: false, error };
  const next = structuredClone(state);
  breakPact(next);
  clansHearClearing(next, index);
  const organ = next.tiles[index].building;
  next.tiles[index].terrain = 'plains';
  next.tiles[index].building = null;
  player(next).credits -= burn ? WEAVE.burnCost : WEAVE.clearCost;
  // Cutting down one of its organs hurts it twice over.
  hurt(next, (burn ? WEAVE.burnHarm : WEAVE.clearHarm) * (organ ? 2 : 1));
  if (burn) player(next).pollution += WEAVE.burnPollution;
  if (burn && next.weave.memory - WEAVE.burnHarm < 1) chronicle(next, 'Your house burned the Weave for the first time.');
  return { ok: true, state: next };
}

/** A season's harm from a house's pollution and its buildings at the forest's edge. */
export function seasonHarm(pollution: number, edge: number): number {
  return Math.min(WEAVE.maxPollutionHarm, pollution * WEAVE.harmPerPollution) + Math.min(WEAVE.maxEdgeHarm, edge * WEAVE.harmPerNeighbour);
}

/**
 * One season for the Weave: it is hurt by pollution and by buildings at its
 * edge, eases when left alone, and its forest creeps into empty land.
 * `pollution` is what your buildings put out this season. Returns news lines.
 */
export function weaveSeason(state: GameState, pollution: number, rand: () => number): string[] {
  const news: string[] = [];
  if (weaveDead(state)) return news;
  const w = state.weave;
  const before = w.attitude;
  const harm = seasonHarm(pollution, forestNeighbours(state).length);
  const health = weaveHealth(state);
  hurt(state, harm + (health < WEAVE.desperateHealth ? WEAVE.desperateHarm : 0));
  if (w.attitude < WEAVE.calmCap) w.attitude = Math.min(WEAVE.calmCap, w.attitude + WEAVE.calm);
  w.attitude = Math.round(w.attitude * 10) / 10;
  w.lastChange = Math.round((w.attitude - before) * 10) / 10;

  if (health >= WEAVE.spreadHealth) {
    let spread = 0;
    const free = (i: number) => {
      const t = state.tiles[i];
      return t.terrain === 'plains' && !t.building && !t.road && !t.owner && i !== player(state).capital;
    };
    for (let i = 0; i < state.tiles.length && spread < WEAVE.spreadMax; i++) {
      if (state.tiles[i].terrain !== 'forest' || rand() >= WEAVE.spreadChance) continue;
      const open = neighbors(i, state.width, state.height).filter(free);
      if (!open.length) continue;
      state.tiles[open[Math.floor(rand() * open.length)]].terrain = 'forest';
      spread++;
    }
    if (spread) news.push(`The Weave's forest crept into ${spread === 1 ? 'a new hex' : `${spread} new hexes`}.`);
  }
  return news;
}

/** Harvesters gather only while the Weave tolerates you. */
export function harvestBlocked(state: GameState, index: number): string | null {
  if (state.tiles[index].building !== 'harvester') return null;
  if (weaveDead(state)) return 'the Weave is dead; nothing grows';
  return state.weave.attitude < WEAVE.harvestMin ? 'the Weave withholds its growth' : null;
}

/** Pollution a building will put out this season, for the hex panel. */
export function buildingHarm(state: GameState, index: number): number {
  const t = state.tiles[index];
  if (!t.building) return 0;
  const edge = !WEAVE.gentle.includes(t.building) && neighbors(index, state.width, state.height).some((n) => state.tiles[n].terrain === 'forest');
  return recipeAt(state, index).pollution * WEAVE.harmPerPollution + (edge ? WEAVE.harmPerNeighbour : 0);
}
