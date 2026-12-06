import { neighbors } from './hex';
import type { ResourceId } from '../data/resources';
import type { GameState, Stock } from './state';

export interface Network {
  /** Building tile indices, sorted. */
  buildings: number[];
  /** Every tile in the network: buildings and roads. */
  tiles: Set<number>;
}

/**
 * Buildings next to each other, or joined by a chain of road hexes, form one
 * network. Goods and power move freely inside a network and not between them.
 * Roads that reach no building are not part of any network.
 */
export function findNetworks(state: GameState): Network[] {
  const { tiles, width, height } = state;
  const linked = (i: number) => tiles[i].building !== null || tiles[i].road;
  const seen = new Uint8Array(tiles.length);
  const networks: Network[] = [];
  for (let start = 0; start < tiles.length; start++) {
    if (seen[start] || tiles[start].building === null) continue;
    const net: Network = { buildings: [], tiles: new Set([start]) };
    const queue = [start];
    seen[start] = 1;
    while (queue.length) {
      const i = queue.pop()!;
      if (tiles[i].building !== null) net.buildings.push(i);
      for (const n of neighbors(i, width, height)) {
        if (!seen[n] && linked(n)) {
          seen[n] = 1;
          net.tiles.add(n);
          queue.push(n);
        }
      }
    }
    net.buildings.sort((a, b) => a - b);
    networks.push(net);
  }
  return networks;
}

/** The network containing a tile, if any. */
export function networkOf(state: GameState, index: number): Network | null {
  return findNetworks(state).find((net) => net.tiles.has(index)) ?? null;
}

function addStock(total: Stock, s: Stock) {
  for (const [r, n] of Object.entries(s)) total[r as ResourceId] = (total[r as ResourceId] ?? 0) + n;
}

/** Total stored goods across all networks, for the resource bar. */
export function totalStock(state: GameState): Stock {
  const total: Stock = {};
  for (const t of state.tiles) addStock(total, t.stock);
  return total;
}

/** Goods stored in a network, given its building tiles. */
export function networkStock(state: GameState, buildings: number[]): Stock {
  const total: Stock = {};
  for (const i of buildings) addStock(total, state.tiles[i].stock);
  return total;
}
