import type { BuildingId } from '../data/buildings';
import type { ResourceId } from '../data/resources';
import type { TerrainId } from '../data/terrain';
import type { TierId } from '../data/tiers';

export const SAVE_VERSION = 2;

export type Stock = Partial<Record<ResourceId, number>>;

export interface Tile {
  terrain: TerrainId;
  building: BuildingId | null;
  tier: TierId;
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
  /** Extra information that isn't a problem, e.g. "nothing to trade". */
  note?: string;
}

/** A standing order for one good, carried out by trade depots each season. */
export interface MarketOrder {
  mode: 'hold' | 'sell' | 'buy';
  /** Sell: keep this many in each network. Buy: top each network up to this many. */
  amount: number;
}

export interface MarketState {
  /** Current price of each tradable good (fractional; trades use the rounded value). */
  prices: Stock;
  history: Partial<Record<ResourceId, number[]>>;
  /** Random wander of the rest of the colony's supply and demand, around 1. */
  supply: Stock;
  demand: Stock;
  orders: Partial<Record<ResourceId, MarketOrder>>;
}

export interface Trade {
  resource: ResourceId;
  /** Positive when sold, negative when bought. */
  amount: number;
  price: number;
}

export interface SeasonReport {
  turn: number;
  creditsBefore: number;
  creditsAfter: number;
  finished: BuildingId[];
  produced: Stock;
  consumed: Stock;
  trades: Trade[];
  wasted: Stock;
  stopped: { index: number; building: BuildingId; reason: string }[];
  /** Prices for next season, and the change from this one. */
  prices: { resource: ResourceId; price: number; change: number }[];
  colonists: {
    before: number;
    after: number;
    born: number;
    arrived: number;
    left: number;
    foodNeeded: number;
    foodEaten: number;
    workers: number;
    employed: number;
    striking: boolean;
    mood: number;
    moodReasons: string[];
  };
  pollution: number;
  goalReachedThisSeason: boolean;
}

export interface GameState {
  version: number;
  seed: number;
  rngState: number;
  factionId: string;
  /** Seasons played so far; 0 is spring of year 1. */
  turn: number;
  credits: number;
  population: number;
  /** 0 to 100. */
  mood: number;
  pollution: number;
  market: MarketState;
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
