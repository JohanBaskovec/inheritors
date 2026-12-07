import { CONFIG } from '../data/config';
import { distance, toCoord } from './hex';
import type { Faction, GameState, Holding } from './state';

/** The faction played from the screen. */
export function player(state: GameState): Faction {
  return state.factions[state.playerId];
}

export function faction(state: GameState, id: string): Faction | undefined {
  return state.factions[id];
}

/** Rival houses run by the computer, in turn order. */
export function rivalHouses(state: GameState): Faction[] {
  return Object.values(state.factions).filter((f) => f.id !== state.playerId && f.kind === 'house');
}

/** Ids of the rival houses. */
export function rivalIds(state: GameState): string[] {
  return rivalHouses(state).map((f) => f.id);
}

/** Whether a tile belongs to a faction. */
export function owns(state: GameState, id: string, index: number): boolean {
  return state.tiles[index].owner === id;
}

/** A faction's buildings, as holdings: its seat first, then by tile. */
export function holdings(state: GameState, id: string): Holding[] {
  const out: Holding[] = [];
  const seat = state.factions[id]?.capital ?? -1;
  state.tiles.forEach((t, i) => {
    if (t.owner !== id || !t.building) return;
    if (i === seat) out.unshift({ index: i, kind: t.building });
    else out.push({ index: i, kind: t.building });
  });
  return out;
}

/** A blank faction record, before its starting goods are set. */
export function newFaction(id: string, kind: string, name: string, color: string, ai: boolean, capital: number): Faction {
  return {
    id,
    kind,
    name,
    color,
    ai,
    credits: 0,
    population: 0,
    mood: 60,
    influence: 0,
    pollution: 0,
    capital,
    headId: null,
    army: { troops: 0, drones: 0, commanderId: null, target: null, siege: 0 },
    orders: {},
    builtThisTurn: [],
    status: {},
    lastReport: null,
    scandal: 0,
  };
}

/** Lets go of a tile with nothing left on it. */
export function releaseIfEmpty(tile: GameState['tiles'][number]) {
  if (!tile.building && !tile.road) tile.owner = null;
}

/** Another house whose home ground (the hexes around its seat) a tile lies in. */
export function homeGroundOf(state: GameState, index: number, fid: string): Faction | undefined {
  if (state.factions[fid]?.kind !== 'house') return undefined;
  const at = toCoord(index, state.width);
  return Object.values(state.factions).find(
    (f) => f.id !== fid && f.kind === 'house' && f.capital >= 0 && distance(at, toCoord(f.capital, state.width)) <= CONFIG.homeRadius,
  );
}
