import { governed } from './court';
import { houseDef } from './houses';
import { FACTIONS } from '../data/factions';

import { LAND } from '../data/land';
import { villageBlock } from './clans';
import { reveal } from './deposits';
import { distance, neighbors, toCoord } from './hex';
import type { GameState } from './state';

/**
 * Land claims. A house builds only on its own land. It starts with the hexes
 * around its landing site and claims more one hex at a time, each touching
 * land it already holds, at a price that grows with the distance from its
 * capital or nearest outpost. Factions that don't claim land (the Weave) hold
 * a hex only while something of theirs stands on it.
 */

/** Whether a faction must claim land before building on it. */
export function claimsLand(state: GameState, fid: string | null): boolean {
  const f = fid ? state.factions[fid] : undefined;
  return !!f && (FACTIONS[f.kind]?.claimsLand ?? false);
}

/** Whose name a held hex goes by. */
export function holderName(state: GameState, fid: string): string {
  return state.factions[fid]?.name ?? houseDef(state, fid)?.name ?? 'another house';
}

/** The hexes claims are priced from: the capital and every outpost. */
export function centres(state: GameState, fid: string): number[] {
  const f = state.factions[fid];
  const out: number[] = [];
  if (f && f.capital >= 0 && state.tiles[f.capital].owner === fid) out.push(f.capital);
  state.tiles.forEach((t, i) => {
    if (t.building === 'outpost' && t.owner === fid) out.push(i);
  });
  return out;
}

/** Hexes from a tile to the faction's nearest centre. Pass `from` (its centres) when asking about many hexes. */
export function centreDistance(state: GameState, index: number, fid: string, from = centres(state, fid)): number {
  const at = toCoord(index, state.width);
  return from.length ? Math.min(...from.map((i) => distance(at, toCoord(i, state.width)))) : 0;
}

/** What a hex costs to claim. */
export function claimPrice(state: GameState, index: number, fid: string): number {
  let hexes = centreDistance(state, index, fid);
  // From an outpost with a governor, each hex costs half.
  const ruled = governed(state, fid);
  if (ruled.length) hexes = Math.min(hexes, Math.ceil(centreDistance(state, index, fid, ruled) / 2));
  return LAND.claimBase + LAND.claimPerHex * hexes;
}

/** What building on a hex costs on top of the building: the claim, if it isn't yours yet. */
export function claimCost(state: GameState, index: number, fid: string): number {
  return claimsLand(state, fid) && state.tiles[index].owner !== fid ? claimPrice(state, index, fid) : 0;
}

/** Why a faction can't take a hex as its land, or null. Doesn't check the price. */
export function claimBlock(state: GameState, index: number, fid: string): string | null {
  const t = state.tiles[index];
  if (t.owner === fid) return 'Already yours';
  if (t.owner) return `Held by ${holderName(state, t.owner)}`;
  const village = villageBlock(state, index);
  if (village) return village;
  if (!neighbors(index, state.width, state.height).some((n) => state.tiles[n].owner === fid)) return 'Must touch your land';
  return null;
}

/**
 * Takes a hex as a faction's land and pays for it, on a state that is
 * already the caller's to change. Claiming the Weave's forest angers it.
 */
export function takeLand(state: GameState, index: number, fid: string) {
  const t = state.tiles[index];
  state.factions[fid].credits -= claimPrice(state, index, fid);
  t.owner = fid;
  if (t.terrain === 'forest' && fid === state.playerId) {
    state.weave.attitude = Math.max(-100, state.weave.attitude - LAND.forestHarm);
    state.weave.memory += LAND.forestHarm;
  }
}

/** Claims the open land around a faction's landing site, free: everything within reach but forest. */
export function claimStart(state: GameState, fid: string) {
  const seat = state.factions[fid].capital;
  if (seat < 0) return;
  const at = toCoord(seat, state.width);
  state.tiles.forEach((t, i) => {
    if (t.owner || t.terrain === 'forest' || villageBlock(state, i)) return;
    if (distance(at, toCoord(i, state.width)) <= LAND.startRadius) t.owner = fid;
  });
  // The ships surveyed where they came down.
  reveal(state, fid, state.tiles.flatMap((_, i) => (distance(at, toCoord(i, state.width)) <= LAND.startRadius ? [i] : [])));
}

/** Lets go of a hex with nothing left on it, for factions that hold land only by standing on it. */
export function releaseIfEmpty(state: GameState, index: number) {
  const t = state.tiles[index];
  if (!t.building && !t.road && !claimsLand(state, t.owner)) t.owner = null;
}
