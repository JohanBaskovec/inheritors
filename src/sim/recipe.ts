import { BUILDINGS, type Amounts } from '../data/buildings';
import { RESOURCE_IDS } from '../data/resources';
import { TERRAIN } from '../data/terrain';
import { TIERS } from '../data/tiers';
import { neighbors } from './hex';
import type { GameState } from './state';

export interface Recipe {
  crew: number;
  inputs: Amounts;
  outputs: Amounts;
  /** Of the outputs, how much comes from neighbour bonuses. */
  bonus: Amounts;
  tradeCapacity: number;
  pollution: number;
}

/** What a building on a tile needs and makes at its tier, with its ground and neighbour bonuses. */
export function recipeAt(state: GameState, index: number): Recipe {
  const tile = state.tiles[index];
  const def = BUILDINGS[tile.building!];
  // A robotics ban runs automated buildings as mechanized.
  const tierId = !def.upgradable ? 'manual' : tile.tier === 'automated' && state.laws?.robotics === 'banned' ? 'mechanized' : tile.tier;
  const tier = TIERS[tierId];
  const inputs: Amounts = {};
  const outputs: Amounts = {};
  const bonus: Amounts = {};
  // The ground helps or hinders: wind on the highlands, heat on volcanic ground.
  const ground = TERRAIN[tile.terrain].yields?.[tile.building!] ?? {};
  for (const r of RESOURCE_IDS) {
    const need = def.inputs[r] ?? 0;
    if (need) inputs[r] = Math.round(need * (r === 'power' ? tier.power : tier.output));
    const make = Math.max(0, (def.outputs[r] ?? 0) + (ground[r] ?? 0));
    if (make) outputs[r] = Math.round(make * tier.output);
  }
  if (tier.upkeepParts) inputs.parts = (inputs.parts ?? 0) + tier.upkeepParts;
  if (def.bonus) {
    const count = neighbors(index, state.width, state.height).filter(
      (n) => state.tiles[n].building === def.bonus!.neighbor && state.tiles[n].owner === tile.owner,
    ).length;
    const times = Math.min(count, def.bonus.max);
    for (const r of RESOURCE_IDS) {
      const extra = (def.bonus.perNeighbor[r] ?? 0) * times;
      if (extra) {
        bonus[r] = extra;
        outputs[r] = (outputs[r] ?? 0) + extra;
      }
    }
  }
  return {
    crew: Math.ceil(def.crew * tier.crew),
    inputs,
    outputs,
    bonus,
    tradeCapacity: Math.round((def.tradeCapacity ?? 0) * tier.output),
    pollution: tier.pollution,
  };
}

/** Total homes: the landed ships plus habitats. */
export function housing(state: GameState, baseHousing: number, fid: string = state.playerId): number {
  return state.tiles.reduce((sum, t) => sum + (t.building && t.owner === fid ? BUILDINGS[t.building].housing ?? 0 : 0), baseHousing);
}
