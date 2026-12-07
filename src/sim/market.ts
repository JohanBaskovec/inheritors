import { BUILDINGS } from '../data/buildings';
import { LAW_EFFECTS } from '../data/laws';
import { MARKET } from '../data/market';
import { RESOURCES, TRADE_IDS, type ResourceId } from '../data/resources';
import { houseEffects } from './family';
import type { NetFlow } from './flow';
import { recipeAt } from './recipe';
import type { GameState, MarketOrder, MarketState, OrderSide, Stock, Trade } from './state';

/**
 * The colony market. Every house trades on it through its trade depots,
 * following standing orders: buying at the start of the season, before
 * anyone works, and selling at the end. Orders are filled one unit at a time,
 * the houses taking turns, and each unit moves the price, so a house that
 * floods the market sells its last units cheap. Between seasons prices drift
 * toward a balance set by what every faction on the planet made and used.
 */

export function newMarket(): MarketState {
  const market: MarketState = { prices: {}, history: {}, made: {}, used: {}, spent: {} };
  for (const r of TRADE_IDS) {
    const base = RESOURCES[r].market!.basePrice;
    market.prices[r] = base;
    market.history[r] = [base];
  }
  return market;
}

/** The price the next unit trades at. */
export function tradePrice(market: MarketState, r: ResourceId): number {
  return Math.max(1, Math.round(market.prices[r] ?? 0));
}

/** A new side of an order, as set from the screen: its limit a little either side of today's price. */
export function defaultSide(market: MarketState, r: ResourceId, side: 'buy' | 'sell'): OrderSide {
  const price = tradePrice(market, r);
  if (side === 'sell') return { limit: Math.max(1, Math.floor(price * MARKET.sellBelow)), perSeason: 0, stock: 0 };
  return { limit: Math.ceil(price * MARKET.buyAbove), perSeason: 0, stock: 20 };
}

/** Every house starts out selling its alloy, whatever the price. */
export function startingOrders(): Partial<Record<ResourceId, MarketOrder>> {
  return { alloy: { sell: { limit: 1, perSeason: 0, stock: 0 } } };
}

/** One unit traded: a sale pushes the price down, a purchase up. */
function nudge(market: MarketState, r: ResourceId, dir: 1 | -1) {
  const p = market.prices[r]! * (1 + (dir * MARKET.impact) / RESOURCES[r].market!.volume);
  market.prices[r] = Math.max(1, p);
}

/** What a house gets for one unit at a market price: its head's trade skill, less the trade tax. */
export function sellPrice(state: GameState, fid: string, market: number): number {
  // The federation's trade tax falls on its members only.
  const tax = state.federation.includes(fid) ? (LAW_EFFECTS.taxRate[state.laws.tax] ?? 0) : 0;
  return Math.round(market * houseEffects(state, fid).sellFactor * (1 - tax));
}

/** What a house pays for one unit at a market price. */
export function buyPrice(state: GameState, fid: string, market: number): number {
  return Math.max(1, Math.round(market * houseEffects(state, fid).buyFactor));
}

/** A depot and how many more goods it can move this season. */
export interface Dock {
  i: number;
  capacity: number;
  /** Its network's goods, once the season's work is done (selling). */
  flow?: NetFlow;
}

/** A house at the market for one half of the season. */
export interface Desk {
  fid: string;
  docks: Dock[];
  /** What it holds of each good, for the order's floor or ceiling. */
  held: Stock;
  /** Units traded this season, for the order's limit per season. */
  count: Stock;
  /** Units and credits, by good, for the season report. */
  ledger: Partial<Record<ResourceId, { amount: number; credits: number }>>;
}

/** A house's trade depots at the start of the season, before anyone works: every one built and not paused. */
export function buyingDesk(state: GameState, fid: string): Desk {
  const docks: Dock[] = [];
  const held: Stock = {};
  state.tiles.forEach((t, i) => {
    if (t.owner !== fid) return;
    for (const [r, n] of Object.entries(t.stock)) held[r as ResourceId] = (held[r as ResourceId] ?? 0) + n;
    if (t.building && BUILDINGS[t.building].tradeCapacity && !t.paused) docks.push({ i, capacity: recipeAt(state, i).tradeCapacity });
  });
  return { fid, docks, held, count: {}, ledger: {} };
}

/** A house's working depots once the season's work is done, with what its networks hold. */
export function sellingDesk(fid: string, docks: Dock[], flows: NetFlow[]): Desk {
  const held: Stock = {};
  for (const r of TRADE_IDS) held[r] = flows.reduce((sum, f) => sum + f.total(r), 0);
  return { fid, docks, held, count: {}, ledger: {} };
}

function record(desk: Desk, r: ResourceId, amount: number, credits: number) {
  const l = (desk.ledger[r] ??= { amount: 0, credits: 0 });
  l.amount += amount;
  l.credits += credits;
}

/** The desk's trades for the season report: sales positive, purchases negative, at the average price. */
export function tradesOf(desk: Desk): Trade[] {
  return TRADE_IDS.flatMap((r) => {
    const l = desk.ledger[r];
    if (!l || !l.amount) return [];
    const price = Math.round(Math.abs(l.credits / l.amount));
    return [price * l.amount === l.credits ? { resource: r, amount: l.amount, price } : { resource: r, amount: l.amount, price, credits: l.credits }];
  });
}

/** Puts goods bought (by order or contract) into a depot; returns how many fit. */
export function receive(state: GameState, desk: Desk, r: ResourceId, n: number): number {
  let moved = 0;
  for (const d of desk.docks) {
    const k = Math.min(n - moved, d.capacity);
    if (k <= 0) continue;
    const stock = state.tiles[d.i].stock;
    stock[r] = (stock[r] ?? 0) + k;
    d.capacity -= k;
    moved += k;
  }
  desk.held[r] = (desk.held[r] ?? 0) + moved;
  return moved;
}

/** Takes goods out through depots that can reach them (selling, by order or contract); returns how many. */
export function ship(desk: Desk, r: ResourceId, n: number): number {
  let moved = 0;
  for (const d of desk.docks) {
    if (!d.flow) continue;
    const site = d.flow.site(d.i);
    const k = Math.min(n - moved, d.capacity, d.flow.reachable(site, r));
    if (k <= 0) continue;
    d.flow.take(site, r, k);
    d.capacity -= k;
    moved += k;
  }
  desk.held[r] = (desk.held[r] ?? 0) - moved;
  return moved;
}

/** The houses take turns, one unit of one good each, starting with a different house each season. */
function roundRobin(state: GameState, desks: Desk[], side: 'buy' | 'sell', one: (desk: Desk, r: ResourceId, order: OrderSide) => boolean) {
  if (!desks.length) return;
  const start = state.turn % desks.length;
  const turns = [...desks.slice(start), ...desks.slice(0, start)];
  // Each house's goods with an order of this kind; dropped once it can trade no more of one.
  const open = new Map(turns.map((d) => [d, TRADE_IDS.filter((r) => state.factions[d.fid].orders[r]?.[side])]));
  let moved = true;
  while (moved) {
    moved = false;
    for (const d of turns) {
      const goods = open.get(d)!;
      for (let k = 0; k < goods.length; k++) {
        const r = goods[k];
        const order = state.factions[d.fid].orders[r]![side]!;
        if ((order.perSeason && (d.count[r] ?? 0) >= order.perSeason) || !one(d, r, order)) {
          goods.splice(k--, 1);
          continue;
        }
        d.count[r] = (d.count[r] ?? 0) + 1;
        moved = true;
      }
    }
  }
}

/** Buy orders, before anyone works: while the price is at or under the limit, the store under the ceiling, and credits and depot room last. */
export function marketBuys(state: GameState, desks: Desk[]) {
  roundRobin(state, desks, 'buy', (desk, r, order) => {
    const market = tradePrice(state.market, r);
    if (market > order.limit || (desk.held[r] ?? 0) >= order.stock) return false;
    const f = state.factions[desk.fid];
    const pay = buyPrice(state, desk.fid, market);
    if (f.credits < pay || !receive(state, desk, r, 1)) return false;
    f.credits -= pay;
    record(desk, r, -1, -pay);
    nudge(state.market, r, 1);
    return true;
  });
}

/** Sell orders, after the season's work: while the price is at or over the limit, the store over the floor, and depot room lasts. */
export function marketSells(state: GameState, desks: Desk[]) {
  roundRobin(state, desks, 'sell', (desk, r, order) => {
    const market = tradePrice(state.market, r);
    if (market < order.limit || (desk.held[r] ?? 0) <= order.stock) return false;
    if (!ship(desk, r, 1)) return false;
    const get = sellPrice(state, desk.fid, market);
    state.factions[desk.fid].credits += get;
    record(desk, r, 1, get);
    nudge(state.market, r, -1);
    return true;
  });
}

/**
 * What a house's buy orders and purchase contracts would bring in at the
 * start of the season if it traded alone, at today's prices: for the
 * forecast. Returns a copy of the state with the goods in its depots, and the
 * trades. Other houses buying the same goods can leave it with less.
 */
export function plannedBuys(state: GameState, fid: string): { state: GameState; trades: Trade[] } {
  const f = state.factions[fid];
  const copy: GameState = {
    ...state,
    tiles: state.tiles.map((t) => (t.owner === fid ? { ...t, stock: { ...t.stock } } : t)),
    factions: { ...state.factions, [fid]: { ...f } },
    market: { ...state.market, prices: { ...state.market.prices } },
  };
  const desk = buyingDesk(copy, fid);
  if (fid === state.playerId) {
    for (const c of state.contracts) {
      if (c.kind !== 'purchase') continue;
      const n = receive(copy, desk, c.resource, Math.min(c.amount, Math.floor(copy.factions[fid].credits / c.price)));
      copy.factions[fid].credits -= n * c.price;
    }
  }
  marketBuys(copy, [desk]);
  return { state: copy, trades: tradesOf(desk) };
}

/**
 * What selling up to `units` would bring a house if it sold alone, from
 * today's price down to its limit: units sold, credits, and the price after.
 */
export function previewSale(state: GameState, fid: string, r: ResourceId, units: number, limit: number): { units: number; credits: number; after: number } {
  const market: MarketState = { ...state.market, prices: { ...state.market.prices } };
  let sold = 0;
  let credits = 0;
  while (sold < units && tradePrice(market, r) >= limit) {
    credits += sellPrice(state, fid, tradePrice(market, r));
    nudge(market, r, -1);
    sold++;
  }
  return { units: sold, credits, after: tradePrice(market, r) };
}

/** The price a good settles toward: its base price, scaled by what the planet uses over what it makes. */
export function balancePrice(r: ResourceId, made: number, used: number): number {
  const { basePrice, volume } = RESOURCES[r].market!;
  const p = basePrice * Math.pow((volume + used) / (volume + made), MARKET.elasticity);
  return Math.min(basePrice * MARKET.ceiling, Math.max(basePrice * MARKET.floor, p));
}

/**
 * Between seasons: prices close part of the gap to their balance, set by what
 * every faction made and used this season (and whatever else wanted the
 * goods, such as wars), and the season's prices go into the history.
 */
export function settlePrices(market: MarketState, made: Stock, used: Stock) {
  for (const r of TRADE_IDS) {
    const use = (used[r] ?? 0) + (market.spent[r] ?? 0);
    const target = balancePrice(r, made[r] ?? 0, use);
    const price = market.prices[r]! + (target - market.prices[r]!) * MARKET.smoothing;
    market.prices[r] = Math.max(1, price);
    const history = market.history[r] ?? [];
    history.push(Math.round(market.prices[r]! * 10) / 10);
    if (history.length > MARKET.historyLength) history.shift();
    market.history[r] = history;
    market.made[r] = made[r] ?? 0;
    market.used[r] = use;
  }
  market.spent = {};
}
