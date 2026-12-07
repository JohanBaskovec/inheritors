import { DEPOSITS, type RareId } from '../data/deposits';
import { LAND } from '../data/land';
import { distance, toCoord } from './hex';
import { createRng } from './rng';
import type { GameState } from './state';

/**
 * What lies in the ground. Every hex is poor, normal or rich ground, and a
 * few hold rare deposits or wrecks. A faction knows a hex's ground only once
 * it has surveyed it.
 */

/** Smooth noise for richness, so rich and poor ground come in patches. */
function patches(seed: number, width: number, height: number): number[] {
  const rng = createRng(seed ^ 0x51ed);
  const cell = 3;
  const gw = Math.ceil(width / cell) + 2;
  const grid = Array.from({ length: gw * (Math.ceil(height / cell) + 2) }, () => rng());
  const out: number[] = [];
  for (let row = 0; row < height; row++) {
    for (let col = 0; col < width; col++) {
      const x = (col + 0.5 * (row & 1)) / cell;
      const y = (row * 0.866) / cell;
      const [x0, y0] = [Math.floor(x), Math.floor(y)];
      const [tx, ty] = [x - x0, y - y0];
      const g = (a: number, b: number) => grid[b * gw + a];
      out.push((g(x0, y0) * (1 - tx) + g(x0 + 1, y0) * tx) * (1 - ty) + (g(x0, y0 + 1) * (1 - tx) + g(x0 + 1, y0 + 1) * tx) * ty);
    }
  }
  return out;
}

/** Lays richness and rare finds into a new map, from the seed alone. Around `avoid` (landing sites) there is no poor ground and no rare find. */
export function placeDeposits(state: GameState, avoid: number[] = []) {
  const { width, height } = state;
  const rich = patches(state.seed, width, height);
  const near = (i: number, r: number) => avoid.some((a) => a >= 0 && distance(toCoord(i, width), toCoord(a, width)) <= r);
  state.tiles.forEach((t, i) => {
    if (t.terrain === 'forest') return;
    if (rich[i] > DEPOSITS.richAbove) t.rich = 'rich';
    // Every house lands on fair ground: none of it poor.
    else if (rich[i] < DEPOSITS.poorBelow && !near(i, LAND.startRadius)) t.rich = 'poor';
  });
  const rng = createRng(state.seed ^ 0x7a11);
  const scale = (width * height) / (48 * 32);
  const far = (i: number) => !near(i, 2);
  for (const def of Object.values(DEPOSITS.rare)) {
    const options = state.tiles.flatMap((t, i) => (def.terrain.includes(t.terrain) && !t.rare && !t.building && far(i) ? [i] : []));
    for (let k = 0; k < Math.max(1, Math.round(def.count * scale)) && options.length; k++) {
      const [i] = options.splice(Math.floor(rng() * options.length), 1);
      state.tiles[i].rare = def.id;
    }
  }
}

/** Whether a faction has surveyed a hex. */
export function knows(state: GameState, index: number, fid: string): boolean {
  return state.tiles[index].surveyed?.includes(fid) ?? false;
}

/** Marks hexes as surveyed by a faction. */
export function reveal(state: GameState, fid: string, indices: Iterable<number>) {
  for (const i of indices) {
    const t = state.tiles[i];
    if (!t.surveyed) t.surveyed = [fid];
    else if (!t.surveyed.includes(fid)) t.surveyed.push(fid);
  }
}

/** The hexes a survey of one hex reveals. */
export function surveyArea(state: GameState, index: number): number[] {
  const at = toCoord(index, state.width);
  return state.tiles.flatMap((_, i) => (distance(at, toCoord(i, state.width)) <= DEPOSITS.surveyRadius ? [i] : []));
}

/** The rare good an extractor on this hex would make, if any. */
export function rareGood(state: GameState, index: number): Exclude<RareId, 'wreck'> | null {
  const r = state.tiles[index].rare;
  return r && r !== 'wreck' ? r : null;
}

/** What richness does to output on a hex, for a building that draws on the ground. */
export function richnessFactor(state: GameState, index: number): number {
  const t = state.tiles[index];
  if (!t.building || !DEPOSITS.appliesTo.includes(t.building) || !t.rich) return 1;
  return DEPOSITS.richness[t.rich];
}
