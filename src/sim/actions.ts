import { BUILDINGS, type BuildingId } from '../data/buildings';
import { CONFIG } from '../data/config';
import { FACTIONS } from '../data/factions';
import type { GameState } from './state';

export type ActionResult = { ok: true; state: GameState } | { ok: false; error: string };

function clone(state: GameState): GameState {
  return structuredClone(state);
}

/** Why a building can't go on a tile, or null if it can. */
export function canBuild(state: GameState, index: number, id: BuildingId): string | null {
  const tile = state.tiles[index];
  const def = BUILDINGS[id];
  if (!FACTIONS[state.factionId].buildable.includes(id)) return 'Not available to your faction';
  if (tile.building) return 'Hex already has a building';
  if (!def.terrain.includes(tile.terrain)) {
    return `Needs ${def.terrain.join(' or ')}`;
  }
  if (state.credits < def.cost) return `Costs ${def.cost} credits, you have ${state.credits}`;
  return null;
}

export function build(state: GameState, index: number, id: BuildingId): ActionResult {
  const error = canBuild(state, index, id);
  if (error) return { ok: false, error };
  const next = clone(state);
  const tile = next.tiles[index];
  tile.building = id;
  tile.road = false;
  next.credits -= BUILDINGS[id].cost;
  next.builtThisTurn.push(id);
  return { ok: true, state: next };
}

export function canBuildRoad(state: GameState, index: number): string | null {
  const tile = state.tiles[index];
  if (!FACTIONS[state.factionId].canBuildRoads) return 'Your faction cannot build roads';
  if (tile.building) return 'Hex already has a building';
  if (tile.road) return 'Hex already has a road';
  if (state.credits < CONFIG.roadCost) {
    return `Costs ${CONFIG.roadCost} credits, you have ${state.credits}`;
  }
  return null;
}

export function buildRoad(state: GameState, index: number): ActionResult {
  const error = canBuildRoad(state, index);
  if (error) return { ok: false, error };
  const next = clone(state);
  next.tiles[index].road = true;
  next.credits -= CONFIG.roadCost;
  return { ok: true, state: next };
}

export function demolishRefund(state: GameState, index: number): number {
  const tile = state.tiles[index];
  const cost = tile.building ? BUILDINGS[tile.building].cost : tile.road ? CONFIG.roadCost : 0;
  return Math.floor(cost * CONFIG.demolishRefund);
}

/** Removes the building or road on a tile. Goods stored there are lost. */
export function demolish(state: GameState, index: number): ActionResult {
  const tile = state.tiles[index];
  if (!tile.building && !tile.road) return { ok: false, error: 'Nothing to demolish' };
  const next = clone(state);
  const t = next.tiles[index];
  next.credits += demolishRefund(state, index);
  if (t.building) {
    const k = next.builtThisTurn.indexOf(t.building);
    if (k >= 0) next.builtThisTurn.splice(k, 1);
    t.building = null;
    t.stock = {};
    delete next.status[index];
  } else {
    t.road = false;
  }
  return { ok: true, state: next };
}
