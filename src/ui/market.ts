import { player } from '../sim/factions';
import { RESOURCES, TRADE_IDS, type ResourceId } from '../data/resources';
import { setOrder } from '../sim/actions';
import { defaultSide, previewSale, tradePrice } from '../sim/market';
import { forecast } from '../sim/forecast';
import { totalStock } from '../sim/network';
import { recipeAt } from '../sim/recipe';
import { dateLabel, type GameState, type MarketOrder, type OrderSide } from '../sim/state';
import { priceChart } from './chart';
import { contractsPanel } from './contracts';
import type { Ctx } from './context';
import { h } from './dom';
import { plural, signed } from './format';

const SIDES: { side: 'buy' | 'sell'; label: string }[] = [
  { side: 'buy', label: 'Buy' },
  { side: 'sell', label: 'Sell' },
];

function stepper(label: string, value: string, less: () => void, more: () => void): HTMLElement {
  return h(
    'div',
    { class: 'stepper' },
    h('span', null, label),
    h('button', { 'aria-label': `Less: ${label}`, onclick: less }, '−'),
    h('b', null, value),
    h('button', { 'aria-label': `More: ${label}`, onclick: more }, '+'),
  );
}

const hasDepot = (state: GameState) => state.tiles.some((t) => t.owner === state.playerId && t.building === 'depot' && !t.paused);

/** What a buy order should bring in this season, or why nothing. */
function buyOutlook(state: GameState, r: ResourceId, side: OrderSide): string {
  const planned = forecast(state).bought.find((t) => t.resource === r);
  if (planned) return `This season: about ${-planned.amount} at ${planned.price} cr each, unless other houses buy first.`;
  if (!hasDepot(state)) return 'This season: nothing. Build a trade depot to buy.';
  const price = tradePrice(state.market, r);
  if (price > side.limit) return `This season: nothing. The price, ${price} cr, is over your limit.`;
  if ((totalStock(state)[r] ?? 0) >= side.stock) return 'This season: nothing. Your store is already full to your mark.';
  return 'This season: nothing. Your depots are busy or your credits are short.';
}

/** What a sell order should bring in after this season's work, or why nothing. */
function sellOutlook(state: GameState, r: ResourceId, side: OrderSide): string {
  if (!hasDepot(state)) return 'This season: nothing. Build a trade depot to sell.';
  const f = forecast(state);
  const room = f.depots.reduce((sum, d) => sum + d.capacity, 0) + f.bought.reduce((sum, t) => sum + t.amount, 0);
  const spare = Math.max(0, (f.stockAfter[r] ?? 0) - side.stock);
  const units = Math.min(spare, Math.max(0, room), side.perSeason || Infinity);
  if (!units) return spare ? 'This season: nothing. Your depots have no room left.' : `This season: nothing. You won't have more than ${side.stock} to spare.`;
  const sale = previewSale(state, state.playerId, r, units, side.limit);
  if (!sale.units) return `This season: nothing. The price, ${tradePrice(state.market, r)} cr, is under your limit.`;
  return `This season: about ${sale.units} for about ${Math.round(sale.credits / sale.units)} cr each, taking the price to ${sale.after} cr, unless other houses sell first.`;
}

function sideControl(ctx: Ctx, r: ResourceId, which: 'buy' | 'sell', order: MarketOrder): HTMLElement {
  const state = ctx.state();
  const side = order[which]!;
  const set = (o: OrderSide) => ctx.apply(setOrder(ctx.state(), r, { ...order, [which]: o }));
  const { basePrice, volume } = RESOURCES[r].market!;
  const priceStep = Math.max(1, Math.round(basePrice * 0.05));
  const step = volume <= 12 ? 1 : 5;
  const sell = which === 'sell';
  const cap = side.perSeason ? `up to ${side.perSeason} a season` : 'as many as your depots can move';
  const text = sell
    ? `Sells after the season's work while the price is at least ${side.limit} cr, ${cap}, keeping ${side.stock} in store.`
    : `Buys at the start of the season, before anyone works, while the price is at most ${side.limit} cr, until you have ${side.stock} in store, ${cap}.`;
  return h(
    'div',
    { class: 'side' },
    h('h3', null, sell ? 'Selling' : 'Buying'),
    stepper(
      sell ? 'Lowest price' : 'Highest price',
      `${side.limit} cr`,
      () => set({ ...side, limit: Math.max(1, side.limit - priceStep) }),
      () => set({ ...side, limit: side.limit + priceStep }),
    ),
    stepper(
      'Most a season',
      side.perSeason ? String(side.perSeason) : 'No limit',
      () => set({ ...side, perSeason: Math.max(0, side.perSeason - step) }),
      () => set({ ...side, perSeason: side.perSeason + step }),
    ),
    stepper(
      sell ? 'Keep in store' : 'Fill store to',
      String(side.stock),
      () => set({ ...side, stock: Math.max(0, side.stock - step) }),
      () => set({ ...side, stock: side.stock + step }),
    ),
    h('p', { class: 'muted' }, text),
    h('p', null, sell ? sellOutlook(state, r, side) : buyOutlook(state, r, side)),
  );
}

function orderControl(ctx: Ctx, r: ResourceId): HTMLElement {
  const state = ctx.state();
  const order = player(state).orders[r] ?? {};
  const toggle = (which: 'buy' | 'sell') => {
    const next: MarketOrder = { ...order };
    if (next[which]) delete next[which];
    else next[which] = defaultSide(ctx.state().market, r, which);
    ctx.apply(setOrder(ctx.state(), r, next));
  };
  const seg = h(
    'div',
    { class: 'seg', role: 'group', 'aria-label': `${RESOURCES[r].name} orders` },
    ...SIDES.map(({ side, label }) =>
      h('button', { class: order[side] ? 'on' : '', 'aria-pressed': String(!!order[side]), onclick: () => toggle(side) }, label),
    ),
  );
  if (!order.buy && !order.sell) return h('div', { class: 'order' }, seg, h('p', { class: 'muted' }, 'Not traded. Tap Buy, Sell or both to set standing orders.'));
  return h('div', { class: 'order' }, seg, order.buy ? sideControl(ctx, r, 'buy', order) : null, order.sell ? sideControl(ctx, r, 'sell', order) : null);
}

export function marketView(ctx: Ctx, rerender: () => void): HTMLElement {
  const state = ctx.state();
  const depots = state.tiles.flatMap((t, i) => (t.building === 'depot' && t.owner === state.playerId ? [i] : []));
  const capacity = depots.reduce((sum, i) => sum + recipeAt(state, i).tradeCapacity, 0);
  const stock = totalStock(state);
  const trades = player(state).lastReport?.trades ?? [];

  const intro = h(
    'section',
    { class: 'panel' },
    h('h2', null, 'Colony market'),
    depots.length
      ? h('p', null, `${plural(depots.length, 'trade depot')} can move ${capacity} goods per season, buying and selling together, contracts first. Depots trade the goods in their own network.`)
      : h('div', { class: 'status warn' }, 'Build a trade depot to buy and sell. Orders below take effect once you have one.'),
    h(
      'p',
      { class: 'muted' },
      'Every house trades here. Buying happens at the start of the season, before anyone works, so what you buy can be used the same season; selling happens after. Orders fill one unit at a time, the houses taking turns, and every unit moves the price: selling pushes it down, buying up. Between seasons prices drift toward a balance set by what the whole planet makes and uses.',
    ),
  );

  const cards = TRADE_IDS.map((r) => {
    const history = state.market.history[r] ?? [];
    const price = tradePrice(state.market, r);
    const prev = history.length > 1 ? Math.round(history[history.length - 2]) : price;
    const traded = trades.filter((t) => t.resource === r);
    const firstTurn = state.turn - history.length + 1;
    return h(
      'section',
      { class: 'panel good' },
      h(
        'div',
        { class: 'good-head' },
        h('h2', null, RESOURCES[r].name),
        h('div', { class: 'price' }, h('b', null, `${price} cr`), h('span', { class: price < prev ? 'down' : price > prev ? 'up' : 'muted' }, price === prev ? 'steady' : `${signed(price - prev)} since last season`)),
      ),
      history.length > 1 ? priceChart(history, firstTurn, dateLabel) : h('p', { class: 'muted' }, 'Price history appears after the first season.'),
      h(
        'p',
        { class: 'muted' },
        `You have ${stock[r] ?? 0}.`,
        state.turn ? ` Last season the planet made ${state.market.made[r] ?? 0} and used ${state.market.used[r] ?? 0}.` : '',
        traded.map((t) => (t.amount > 0 ? ` Sold ${t.amount} last season.` : ` Bought ${-t.amount} last season.`)).join(''),
      ),
      orderControl(ctx, r),
    );
  });

  return h('div', { class: 'page' }, intro, contractsPanel(ctx, rerender), ...cards);
}
