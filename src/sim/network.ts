import type { ResourceId } from '../data/resources';
import { ROADS } from '../data/transport';
import { neighbors } from './hex';
import type { GameState, Stock } from './state';

export interface Network {
  /** Building tile indices, sorted. */
  buildings: number[];
  /** Every tile in the network: buildings and roads. */
  tiles: Set<number>;
  roads: number[];
  /**
   * Sites: groups of buildings that touch each other, each sorted. Goods
   * move freely inside a site; between sites they travel by road.
   */
  sites: number[][];
  /** Goods per season the network can move between its sites: its weakest road. */
  capacity: number;
}

/**
 * Buildings next to each other, or joined by a chain of road hexes, form one
 * network. Goods and power move inside a network and not between them.
 * Roads that reach no building are not part of any network.
 */
export function findNetworks(state: GameState, fid: string = state.playerId): Network[] {
  const { tiles, width, height } = state;
  const linked = (i: number) => tiles[i].owner === fid && (tiles[i].building !== null || tiles[i].road !== null);
  const seen = new Uint8Array(tiles.length);
  const networks: Network[] = [];
  for (let start = 0; start < tiles.length; start++) {
    if (seen[start] || tiles[start].building === null || tiles[start].owner !== fid) continue;
    const net: Network = { buildings: [], tiles: new Set([start]), roads: [], sites: [], capacity: Infinity };
    const queue = [start];
    seen[start] = 1;
    while (queue.length) {
      const i = queue.pop()!;
      if (tiles[i].building !== null) net.buildings.push(i);
      else {
        net.roads.push(i);
        net.capacity = Math.min(net.capacity, ROADS[tiles[i].road!].capacity);
      }
      for (const n of neighbors(i, width, height)) {
        if (!seen[n] && linked(n)) {
          seen[n] = 1;
          net.tiles.add(n);
          queue.push(n);
        }
      }
    }
    net.buildings.sort((a, b) => a - b);
    net.roads.sort((a, b) => a - b);
    net.sites = findSites(state, net.buildings);
    networks.push(net);
  }
  return networks;
}

function findSites(state: GameState, buildings: number[]): number[][] {
  const inNet = new Set(buildings);
  const seen = new Set<number>();
  const sites: number[][] = [];
  for (const start of buildings) {
    if (seen.has(start)) continue;
    const site: number[] = [];
    const queue = [start];
    seen.add(start);
    while (queue.length) {
      const i = queue.pop()!;
      site.push(i);
      for (const n of neighbors(i, state.width, state.height)) {
        if (inNet.has(n) && !seen.has(n)) {
          seen.add(n);
          queue.push(n);
        }
      }
    }
    sites.push(site.sort((a, b) => a - b));
  }
  return sites;
}

/** The network containing a tile, if any, among its owner's networks. */
export function networkOf(state: GameState, index: number): Network | null {
  return findNetworks(state, state.tiles[index].owner ?? state.playerId).find((net) => net.tiles.has(index)) ?? null;
}

function addStock(total: Stock, s: Stock) {
  for (const [r, n] of Object.entries(s)) total[r as ResourceId] = (total[r as ResourceId] ?? 0) + n;
}

/** A faction's stored goods across all its networks, for the resource bar. */
export function totalStock(state: GameState, fid: string = state.playerId): Stock {
  const total: Stock = {};
  for (const t of state.tiles) if (t.owner === fid) addStock(total, t.stock);
  return total;
}

/** Goods stored on a set of building tiles. */
export function networkStock(state: GameState, buildings: number[]): Stock {
  const total: Stock = {};
  for (const i of buildings) addStock(total, state.tiles[i].stock);
  return total;
}
