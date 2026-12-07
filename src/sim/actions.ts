import { sees } from './fog';
import { claimBlock, claimCost, claimPrice, claimsLand, holderName, releaseIfEmpty, takeLand } from './land';
import { houseEffects } from './family';
import { BUILDINGS, type BuildingId } from '../data/buildings';
import { CONFIG } from '../data/config';
import { TERRAIN } from '../data/terrain';
import { FACTIONS } from '../data/factions';
import type { ResourceId } from '../data/resources';
import { nextTier } from '../data/tiers';
import { ROADS, type RoadId } from '../data/transport';
import { networkOf, networkStock } from './network';
import type { GameState, MarketOrder, OrderSide } from './state';
import { villageBlock } from './clans';
import { DEPOSITS } from '../data/deposits';
import { knows, rareGood, reveal, surveyArea } from './deposits';
import { chronicle } from './family';
import { distance, toCoord } from './hex';

export type ActionResult = { ok: true; state: GameState } | { ok: false; error: string };

let inPlace = false;

/**
 * Runs actions on the state they are given instead of on a copy, for the
 * computer's moves on a state that is already its own to change. A refused
 * action still changes nothing.
 */
export function inPlaceActions<T>(fn: () => T): T {
  const was = inPlace;
  inPlace = true;
  try {
    return fn();
  } finally {
    inPlace = was;
  }
}

/** Counts actions taken, so the computer can tell when what it worked out about a state is stale. */
export let actionCount = 0;

function clone(state: GameState): GameState {
  actionCount++;
  return inPlace ? state : structuredClone(state);
}

/** What a building costs, after the head of the house's industry discount. */
export function buildCost(state: GameState, id: BuildingId, fid: string = state.playerId): number {
  return Math.round(BUILDINGS[id].cost * houseEffects(state, fid).buildFactor);
}

/** What a road or rail costs, after the industry discount. */
export function roadCost(state: GameState, kind: RoadId, fid: string = state.playerId): number {
  return Math.round(ROADS[kind].cost * houseEffects(state, fid).buildFactor);
}

/** A building and the land under it, if the hex still has to be claimed. */
export function buildPrice(state: GameState, index: number, id: BuildingId, fid: string = state.playerId): number {
  return buildCost(state, id, fid) + claimCost(state, index, fid);
}

/** A road and the land under it. */
export function roadPrice(state: GameState, index: number, fid: string = state.playerId): number {
  return roadCost(state, 'road', fid) + claimCost(state, index, fid);
}

/** Why a faction may not put anything on a hex: someone else's, a village's, or not land it can claim. */
function landBlock(state: GameState, index: number, fid: string): string | null {
  const tile = state.tiles[index];
  if (tile.owner && tile.owner !== fid) return `Held by ${holderName(state, tile.owner)}`;
  if (tile.building) return 'Hex already has a building';
  if (claimsLand(state, fid) && tile.owner !== fid) return claimBlock(state, index, fid);
  return villageBlock(state, index);
}

/** Why a building can't go on a tile, or null if it can. A hex not yet yours is claimed with it. */
export function canBuild(state: GameState, index: number, id: BuildingId, fid: string = state.playerId): string | null {
  const tile = state.tiles[index];
  const def = BUILDINGS[id];
  if (!FACTIONS[state.factions[fid].kind].buildable.includes(id)) return 'Not available to your faction';
  const land = landBlock(state, index, fid);
  if (land) return land;
  if (!def.terrain.includes(tile.terrain)) {
    const names = def.terrain.map((t) => TERRAIN[t].name.toLowerCase());
    return `Needs ${names.length > 1 ? `${names.slice(0, -1).join(', ')} or ${names[names.length - 1]}` : names[0]}`;
  }
  if (def.deposit) {
    if (!rareGood(state, index) || !knows(state, index, fid)) return 'Needs a surveyed rare deposit';
  }
  const cost = buildPrice(state, index, id, fid);
  if (state.factions[fid].credits < cost) return `Costs ${cost} credits, you have ${state.factions[fid].credits}`;
  return null;
}

export function build(state: GameState, index: number, id: BuildingId, fid: string = state.playerId): ActionResult {
  const error = canBuild(state, index, id, fid);
  if (error) return { ok: false, error };
  const next = clone(state);
  const tile = next.tiles[index];
  if (claimsLand(next, fid) && tile.owner !== fid) takeLand(next, index, fid);
  tile.building = id;
  tile.tier = 'manual';
  tile.road = null;
  tile.owner = fid;
  // Building on it shows what the ground is like.
  reveal(next, fid, [index]);
  next.factions[fid].credits -= buildCost(state, id, fid);
  next.factions[fid].builtThisTurn.push(id);
  return { ok: true, state: next };
}

export function canBuildRoad(state: GameState, index: number, fid: string = state.playerId): string | null {
  const tile = state.tiles[index];
  if (!FACTIONS[state.factions[fid].kind].canBuildRoads) return 'Your faction cannot build roads';
  const land = landBlock(state, index, fid);
  if (land) return land;
  if (tile.road) return 'Hex already has a road';
  if (tile.terrain === 'forest') return 'Clear the forest first';
  const cost = roadPrice(state, index, fid);
  if (state.factions[fid].credits < cost) return `Costs ${cost} credits, you have ${state.factions[fid].credits}`;
  return null;
}

export function buildRoad(state: GameState, index: number, fid: string = state.playerId): ActionResult {
  const error = canBuildRoad(state, index, fid);
  if (error) return { ok: false, error };
  const next = clone(state);
  if (claimsLand(next, fid) && next.tiles[index].owner !== fid) takeLand(next, index, fid);
  next.tiles[index].road = 'road';
  next.tiles[index].owner = fid;
  next.factions[fid].credits -= roadCost(state, 'road', fid);
  return { ok: true, state: next };
}

export function canUpgradeRoad(state: GameState, index: number, fid: string = state.playerId): string | null {
  if (state.tiles[index].owner !== fid) return 'Not yours';
  const road = state.tiles[index].road;
  const to = road ? ROADS[road].upgradesTo : undefined;
  if (!to) return 'Cannot be upgraded';
  if (state.factions[fid].credits < roadCost(state, to, fid)) return `Costs ${roadCost(state, to, fid)} credits, you have ${state.factions[fid].credits}`;
  return null;
}

/** Upgrades a road hex, e.g. road to rail. */
export function upgradeRoad(state: GameState, index: number, fid: string = state.playerId): ActionResult {
  const error = canUpgradeRoad(state, index, fid);
  if (error) return { ok: false, error };
  const next = clone(state);
  const to = ROADS[state.tiles[index].road!].upgradesTo!;
  next.tiles[index].road = to;
  next.factions[fid].credits -= roadCost(state, to, fid);
  return { ok: true, state: next };
}

/** Cost of the next automation tier for the building on a tile, or null if none. */
export function upgradeCost(state: GameState, index: number): { credits: number; parts: number } | null {
  const tile = state.tiles[index];
  if (!tile.building || !BUILDINGS[tile.building].upgradable) return null;
  const tier = nextTier(tile.tier);
  if (!tier?.upgrade) return null;
  return {
    credits: Math.round(BUILDINGS[tile.building].cost * tier.upgrade.costFactor * houseEffects(state, tile.owner ?? state.playerId).upgradeFactor),
    parts: tier.upgrade.parts,
  };
}

export function canUpgrade(state: GameState, index: number, fid: string = state.playerId): string | null {
  if (state.tiles[index].owner !== fid) return 'Not yours';
  const cost = upgradeCost(state, index);
  if (!cost) return 'Cannot be upgraded further';
  if (state.laws.robotics === 'banned' && nextTier(state.tiles[index].tier)?.id === 'automated') return 'The council has banned automation';
  if (state.factions[fid].credits < cost.credits) return `Costs ${cost.credits} credits, you have ${state.factions[fid].credits}`;
  const net = networkOf(state, index);
  const parts = net ? (networkStock(state, net.buildings).parts ?? 0) : 0;
  if (parts < cost.parts) return `Needs ${cost.parts} machine parts in this network, has ${parts}`;
  return null;
}

/** Moves a building up one automation tier, paying credits and machine parts from its network. */
export function upgrade(state: GameState, index: number, fid: string = state.playerId): ActionResult {
  const error = canUpgrade(state, index, fid);
  if (error) return { ok: false, error };
  const cost = upgradeCost(state, index)!;
  const next = clone(state);
  const tile = next.tiles[index];
  tile.tier = nextTier(tile.tier)!.id;
  next.factions[fid].credits -= cost.credits;
  let parts = cost.parts;
  for (const i of networkOf(next, index)!.buildings) {
    const have = next.tiles[i].stock.parts ?? 0;
    const take = Math.min(have, parts);
    if (take) next.tiles[i].stock.parts = have - take;
    parts -= take;
  }
  // Parts used up count toward what the planet uses, for prices.
  next.market.spent.parts = (next.market.spent.parts ?? 0) + cost.parts;
  return { ok: true, state: next };
}

export function demolishRefund(state: GameState, index: number): number {
  const tile = state.tiles[index];
  const cost = tile.building ? BUILDINGS[tile.building].cost : tile.road ? ROADS[tile.road].cost : 0;
  return Math.floor(cost * CONFIG.demolishRefund);
}

/**
 * Removes the building or road on a tile. Goods stored on a demolished
 * building move to another building in its network, if there is one.
 */
export function demolish(state: GameState, index: number, fid: string = state.playerId): ActionResult {
  const tile = state.tiles[index];
  if (!tile.building && !tile.road) return { ok: false, error: 'Nothing to demolish' };
  if (tile.owner !== fid) return { ok: false, error: 'Not yours' };
  const next = clone(state);
  const t = next.tiles[index];
  next.factions[fid].credits += demolishRefund(state, index);
  if (t.building) {
    const heir = networkOf(state, index)?.buildings.find((i) => i !== index);
    if (heir !== undefined) {
      const dest = next.tiles[heir].stock;
      for (const [r, n] of Object.entries(t.stock)) dest[r as ResourceId] = (dest[r as ResourceId] ?? 0) + n;
    }
    const k = next.factions[fid].builtThisTurn.indexOf(t.building);
    if (k >= 0) next.factions[fid].builtThisTurn.splice(k, 1);
    t.building = null;
    delete t.paused;
    t.tier = 'manual';
    t.stock = {};
    delete next.factions[fid].status[index];
  } else {
    t.road = null;
  }
  releaseIfEmpty(next, index);
  return { ok: true, state: next };
}

/** Why a faction can't survey a hex, or null if it can. */
export function canSurvey(state: GameState, index: number, fid: string = state.playerId): string | null {
  if (!claimsLand(state, fid)) return 'Your faction does not survey';
  if (!sees(state, index, fid)) return 'Out of sight';
  if (surveyArea(state, index).every((i) => knows(state, i, fid))) return 'Already surveyed';
  if (state.factions[fid].credits < DEPOSITS.surveyCost) return `Costs ${DEPOSITS.surveyCost} credits, you have ${state.factions[fid].credits}`;
  return null;
}

/** Surveys a hex and the hexes around it: their richness and any rare finds become known. */
export function survey(state: GameState, index: number, fid: string = state.playerId): ActionResult {
  const error = canSurvey(state, index, fid);
  if (error) return { ok: false, error };
  const next = clone(state);
  next.factions[fid].credits -= DEPOSITS.surveyCost;
  reveal(next, fid, surveyArea(next, index));
  return { ok: true, state: next };
}

/** Why a faction can't salvage a hex, or null if it can. */
export function canSalvage(state: GameState, index: number, fid: string = state.playerId): string | null {
  const t = state.tiles[index];
  if (t.rare !== 'wreck' || !knows(state, index, fid)) return 'No known wreck here';
  if (t.owner !== fid) return 'Claim the land first';
  if (state.factions[fid].credits < DEPOSITS.salvageCost) return `Costs ${DEPOSITS.salvageCost} credits, you have ${state.factions[fid].credits}`;
  return null;
}

/**
 * Strips a wreck, once: credits and machine parts, stored at the nearest of
 * your buildings, and a page of its story in the chronicle.
 */
export function salvage(state: GameState, index: number, fid: string = state.playerId): ActionResult {
  const error = canSalvage(state, index, fid);
  if (error) return { ok: false, error };
  const next = clone(state);
  const f = next.factions[fid];
  delete next.tiles[index].rare;
  f.credits += DEPOSITS.salvageCredits - DEPOSITS.salvageCost;
  const at = toCoord(index, next.width);
  const store = next.tiles
    .map((_, i) => i)
    .filter((i) => next.tiles[i].building && next.tiles[i].owner === fid)
    .sort((a, b) => distance(at, toCoord(a, next.width)) - distance(at, toCoord(b, next.width)) || a - b)[0];
  if (store !== undefined) next.tiles[store].stock.parts = (next.tiles[store].stock.parts ?? 0) + DEPOSITS.salvageParts;
  if (fid === next.playerId) {
    const lore = DEPOSITS.wreckLore;
    const n = (f.salvaged = (f.salvaged ?? 0) + 1);
    chronicle(next, `Salvage crews stripped a wreck from a lost expedition. ${lore[(n - 1) % lore.length]}`);
  }
  return { ok: true, state: next };
}

/** Why a faction can't claim a hex, or null if it can. */
export function canClaim(state: GameState, index: number, fid: string = state.playerId): string | null {
  if (!claimsLand(state, fid)) return 'Your faction does not claim land';
  const why = claimBlock(state, index, fid);
  if (why) return why;
  const price = claimPrice(state, index, fid);
  if (state.factions[fid].credits < price) return `Costs ${price} credits, you have ${state.factions[fid].credits}`;
  return null;
}

/** Claims a hex as the faction's land, to build on later. */
export function claim(state: GameState, index: number, fid: string = state.playerId): ActionResult {
  const error = canClaim(state, index, fid);
  if (error) return { ok: false, error };
  const next = clone(state);
  takeLand(next, index, fid);
  return { ok: true, state: next };
}

/** Whether a building can be switched off: anything with a crew or inputs. */
export function canPause(state: GameState, index: number, fid: string = state.playerId): string | null {
  const b = state.tiles[index].building;
  if (!b) return 'No building here';
  if (state.tiles[index].owner !== fid) return 'Not yours';
  const def = BUILDINGS[b];
  if (def.housing || (!def.crew && !Object.keys(def.inputs).length)) return 'Nothing to switch off';
  return null;
}

/** Switches a building off or back on. A paused building needs no crew and makes nothing. */
export function setPaused(state: GameState, index: number, paused: boolean, fid: string = state.playerId): ActionResult {
  const error = canPause(state, index, fid);
  if (error) return { ok: false, error };
  const next = clone(state);
  if (paused) next.tiles[index].paused = true;
  else delete next.tiles[index].paused;
  return { ok: true, state: next };
}

export function setOrder(state: GameState, resource: ResourceId, order: MarketOrder, fid: string = state.playerId): ActionResult {
  const next = clone(state);
  const whole = (n: number) => Math.max(0, Math.round(n));
  const side = (o: OrderSide | undefined) => (o ? { limit: Math.max(1, whole(o.limit)), perSeason: whole(o.perSeason), stock: whole(o.stock) } : undefined);
  const buy = side(order.buy);
  const sell = side(order.sell);
  // Selling must ask more than buying pays, or the two sides would trade with each other.
  if (buy && sell && sell.limit <= buy.limit) sell.limit = buy.limit + 1;
  const kept: MarketOrder = {};
  if (buy) kept.buy = buy;
  if (sell) kept.sell = sell;
  if (buy || sell) next.factions[fid].orders[resource] = kept;
  else delete next.factions[fid].orders[resource];
  return { ok: true, state: next };
}
