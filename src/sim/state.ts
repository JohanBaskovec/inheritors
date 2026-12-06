import type { BuildingId } from '../data/buildings';
import type { ResourceId } from '../data/resources';
import type { TerrainId } from '../data/terrain';

export const SAVE_VERSION = 1;

export type Stock = Partial<Record<ResourceId, number>>;

export interface Tile {
  terrain: TerrainId;
  building: BuildingId | null;
  road: boolean;
  /**
   * Goods stored on this tile. Each connected network keeps its leftovers
   * on its first building, so goods can't jump between unconnected sites.
   */
  stock: Stock;
}

export interface BuildingStatus {
  running: boolean;
  /** Why it stopped, e.g. "needs 3 power, has 1". */
  reason?: string;
}

export interface SeasonReport {
  turn: number;
  creditsBefore: number;
  creditsAfter: number;
  finished: BuildingId[];
  produced: Stock;
  consumed: Stock;
  sold: { resource: ResourceId; amount: number; price: number; earned: number }[];
  wasted: Stock;
  stopped: { index: number; building: BuildingId; reason: string }[];
  prices: Partial<Record<ResourceId, number>>;
  goalReachedThisSeason: boolean;
}

export interface GameState {
  version: number;
  seed: number;
  factionId: string;
  /** Seasons played so far; 0 is spring of year 1. */
  turn: number;
  credits: number;
  width: number;
  height: number;
  tiles: Tile[];
  landingSite: number;
  /** Buildings placed this turn, reported as finished at end of turn. */
  builtThisTurn: BuildingId[];
  /** Status of each building from the last season, by tile index. */
  status: Record<number, BuildingStatus>;
  lastReport: SeasonReport | null;
  /** Turn on which the credits goal was first reached. */
  goalReachedTurn: number | null;
}

const SEASONS = ['Spring', 'Summer', 'Autumn', 'Winter'];

export function seasonName(turn: number): string {
  return SEASONS[turn % 4];
}

export function yearOf(turn: number): number {
  return Math.floor(turn / 4) + 1;
}

export function dateLabel(turn: number): string {
  return `${seasonName(turn)}, year ${yearOf(turn)}`;
}
