import { MARKET } from '../data/market';
import { RESOURCES, TRADE_IDS, type ResourceId } from '../data/resources';
import type { MarketState, Stock } from './state';

export function newMarket(): MarketState {
  const market: MarketState = { prices: {}, history: {}, supply: {}, demand: {}, orders: {} };
  for (const r of TRADE_IDS) {
    const base = RESOURCES[r].market!.basePrice;
    market.prices[r] = base;
    market.history[r] = [base];
    market.supply[r] = 1;
    market.demand[r] = 1;
    market.orders[r] = { mode: r === 'alloy' ? 'sell' : 'hold', amount: 0 };
  }
  return market;
}

/** The price trades happen at this season. */
export function tradePrice(market: MarketState, r: ResourceId): number {
  return Math.max(1, Math.round(market.prices[r] ?? 0));
}

function wander(value: number, rand: () => number): number {
  let v = value * (1 + (rand() - 0.5) * 2 * MARKET.drift);
  v += (1 - v) * MARKET.revert;
  return Math.min(MARKET.driftMax, Math.max(MARKET.driftMin, v));
}

/**
 * Moves prices for next season. The rest of the colony supplies and demands
 * `volume` of each good (wandering randomly); the player's sales add supply
 * and purchases add demand.
 */
export function updatePrices(market: MarketState, sold: Stock, bought: Stock, rand: () => number) {
  for (const r of TRADE_IDS) {
    const { basePrice, volume } = RESOURCES[r].market!;
    market.supply[r] = wander(market.supply[r] ?? 1, rand);
    market.demand[r] = wander(market.demand[r] ?? 1, rand);
    const demand = volume * market.demand[r]! + (bought[r] ?? 0);
    const supply = volume * market.supply[r]! + (sold[r] ?? 0);
    const target = basePrice * Math.pow(demand / supply, MARKET.elasticity);
    const price = market.prices[r]! + (target - market.prices[r]!) * MARKET.smoothing;
    market.prices[r] = Math.max(1, price);
    const history = market.history[r] ?? [];
    history.push(Math.round(market.prices[r]! * 10) / 10);
    if (history.length > MARKET.historyLength) history.shift();
    market.history[r] = history;
  }
}
