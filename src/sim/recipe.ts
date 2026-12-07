import { directorAt, directorBoost } from './court';
import { BUILDINGS, type Amounts } from '../data/buildings';
import { RESOURCE_IDS } from '../data/resources';
import { DEPOSITS } from '../data/deposits';
import { TERRAIN } from '../data/terrain';
import { rareGood, richnessFactor } from './deposits';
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

/** What a building on a tile needs and makes at its tier, with its ground, richness and neighbour bonuses. */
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
  const richness = richnessFactor(state, index);
  for (const r of RESOURCE_IDS) {
    const need = def.inputs[r] ?? 0;
    if (need) inputs[r] = Math.round(need * (r === 'power' ? tier.power : tier.output));
    const base = def.deposit && r === rareGood(state, index) ? DEPOSITS.extractorOutput : (def.outputs[r] ?? 0);
    // Rich ground yields more, poor ground less.
    const make = Math.round(Math.max(0, base + (ground[r] ?? 0)) * richness);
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
  // A director gets more out of a building with fewer hands.
  let crew = Math.ceil(def.crew * tier.crew);
  const director = tile.owner && state.factions?.[tile.owner]?.court?.length ? directorAt(state, index) : undefined;
  if (director) {
    const share = directorBoost(director);
    for (const r of RESOURCE_IDS) {
      if (!outputs[r]) continue;
      outputs[r] = outputs[r]! + Math.max(1, Math.round(outputs[r]! * share));
    }
    if (crew > 1) crew -= 1;
  }
  return {
    crew,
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
