import { spiedSeats } from './court';
import type { BuildingId } from '../data/buildings';
import { LAND } from '../data/land';
import type { TierId } from '../data/tiers';
import type { RoadId } from '../data/transport';
import { actionCount } from './actions';
import { centres, claimsLand } from './land';
import { neighbors } from './hex';
import type { GameState, Tile } from './state';

/**
 * Fog of war. A house sees the hexes near its land, and farther from its
 * capital and outposts. Hexes it has seen stay explored: their ground stays
 * known, and the player's map shows what stood there when last seen. The
 * computer's houses plan only on what they can see. The Weave, a planet-wide
 * network, feels all of it: factions that don't claim land see everything.
 */

/** What a house remembers of a hex out of sight. */
export interface Seen {
  owner: string | null;
  building: BuildingId | null;
  tier: TierId;
  road: RoadId | null;
}

export type Sight = 'visible' | 'remembered' | 'unknown';

const visibleCache = new WeakMap<GameState, Map<string, { at: number; set: Set<number> }>>();

/** Whether a faction sees the whole planet. */
export function seesAll(state: GameState, fid: string): boolean {
  return !claimsLand(state, fid);
}

/** The hexes a house sees now, or null if it sees everything. */
export function visible(state: GameState, fid: string): Set<number> | null {
  if (seesAll(state, fid)) return null;
  let byFaction = visibleCache.get(state);
  if (!byFaction) visibleCache.set(state, (byFaction = new Map()));
  const hit = byFaction.get(fid);
  if (hit && hit.at === actionCount) return hit.set;
  const set = lookFrom(state, fid);
  byFaction.set(fid, { at: actionCount, set });
  return set;
}

function lookFrom(state: GameState, fid: string): Set<number> {
  const range = new Int8Array(state.tiles.length).fill(-1);
  const top = Math.max(LAND.sight, LAND.centreSight);
  const buckets: number[][] = Array.from({ length: top + 1 }, () => []);
  const seed = (i: number, r: number) => {
    if (range[i] >= r) return;
    range[i] = r;
    buckets[r].push(i);
  };
  state.tiles.forEach((t, i) => {
    if (t.owner === fid) seed(i, LAND.sight);
  });
  for (const c of centres(state, fid)) seed(c, LAND.centreSight);
  // Spies send word of what is around the seats they are planted at.
  for (const c of spiedSeats(state, fid)) seed(c, LAND.centreSight);
  for (let r = top; r > 0; r--) {
    for (const i of buckets[r]) {
      if (range[i] !== r) continue;
      for (const n of neighbors(i, state.width, state.height)) seed(n, r - 1);
    }
  }
  const out = new Set<number>();
  range.forEach((r, i) => {
    if (r >= 0) out.add(i);
  });
  return out;
}

/** Whether a house sees a hex now. */
export function sees(state: GameState, index: number, fid: string): boolean {
  const v = visible(state, fid);
  return !v || v.has(index);
}

function exploredBit(state: GameState, index: number, fid: string): boolean {
  const words = state.factions[fid]?.explored;
  return !!words && ((words[index >> 5] ?? 0) & (1 << (index & 31))) !== 0;
}

/** Whether a house has ever seen a hex (or sees it now). */
export function explored(state: GameState, index: number, fid: string): boolean {
  return sees(state, index, fid) || exploredBit(state, index, fid);
}

/** What a house knows of a hex: in sight, remembered, or never seen. */
export function sightOf(state: GameState, index: number, fid: string): Sight {
  if (sees(state, index, fid)) return 'visible';
  return exploredBit(state, index, fid) ? 'remembered' : 'unknown';
}

/**
 * Marks what a house sees now as explored and, for the player, remembers what
 * stands on other factions' hexes in sight. Run when the game starts and at
 * both ends of each season.
 */
export function look(state: GameState, fid: string) {
  if (seesAll(state, fid)) return;
  // Worked out afresh: the season changes land without counting as an action.
  const v = lookFrom(state, fid);
  let byFaction = visibleCache.get(state);
  if (!byFaction) visibleCache.set(state, (byFaction = new Map()));
  byFaction.set(fid, { at: actionCount, set: v });
  const f = state.factions[fid];
  const words = (f.explored ??= new Array(Math.ceil(state.tiles.length / 32)).fill(0));
  for (const i of v) words[i >> 5] |= 1 << (i & 31);
  if (fid !== state.playerId) return;
  const memory = (f.memory ??= {});
  for (const i of v) {
    const t = state.tiles[i];
    if (t.owner !== fid && (t.owner || t.building || t.road)) memory[i] = { owner: t.owner, building: t.building, tier: t.tier, road: t.road };
    else delete memory[i];
  }
}

/** Every house looks around. */
export function lookAll(state: GameState) {
  for (const fid of Object.keys(state.factions)) look(state, fid);
}

const foggedCache = new WeakMap<GameState, { at: number; view: GameState }>();

/**
 * The world as the player knows it: hexes in sight as they are, remembered
 * hexes as last seen, hexes never seen as bare ground with nothing known of
 * them. For drawing and describing the map; never feed it back into the sim.
 */
export function fogged(state: GameState): GameState {
  const fid = state.playerId;
  if (seesAll(state, fid)) return state;
  const hit = foggedCache.get(state);
  if (hit && hit.at === actionCount) return hit.view;
  const memory = state.factions[fid].memory ?? {};
  const tiles = state.tiles.map((t, i): Tile => {
    const s = sightOf(state, i, fid);
    if (s === 'visible') return t;
    if (s === 'remembered') {
      const m = memory[i];
      return { ...t, owner: m?.owner ?? null, building: m?.building ?? null, tier: m?.tier ?? 'manual', road: m?.road ?? null, stock: {}, paused: undefined };
    }
    return { terrain: t.terrain, owner: null, building: null, tier: 'manual', road: null, stock: {} };
  });
  const clans = state.clans.filter((c) => explored(state, c.village, fid));
  const view = { ...state, tiles, clans };
  foggedCache.set(state, { at: actionCount, view });
  return view;
}
