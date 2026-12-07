import { player } from '../sim/factions';
import { RESOURCES, TRADE_IDS, type ResourceId } from '../data/resources';
import { setOrder } from '../sim/actions';
import { tradePrice } from '../sim/market';
import { totalStock } from '../sim/network';
import { recipeAt } from '../sim/recipe';
import { dateLabel, type MarketOrder } from '../sim/state';
import { priceChart } from './chart';
import { contractsPanel } from './contracts';
import type { Ctx } from './context';
import { h } from './dom';
import { plural, signed } from './format';

const MODES: { mode: MarketOrder['mode']; label: string }[] = [
  { mode: 'hold', label: 'Hold' },
  { mode: 'sell', label: 'Sell' },
  { mode: 'buy', label: 'Buy' },
];

function orderControl(ctx: Ctx, r: ResourceId): HTMLElement {
  const order = player(ctx.state()).orders[r] ?? { mode: 'hold', amount: 0 };
  const set = (o: MarketOrder) => ctx.apply(setOrder(ctx.state(), r, o));
  const step = r === 'parts' ? 1 : 5;
  const seg = h(
    'div',
    { class: 'seg', role: 'group', 'aria-label': `${RESOURCES[r].name} order` },
    ...MODES.map(({ mode, label }) =>
      h(
        'button',
        { class: order.mode === mode ? 'on' : '', 'aria-pressed': String(order.mode === mode), onclick: () => set({ ...order, mode }) },
        label,
      ),
    ),
  );
  if (order.mode === 'hold') return h('div', { class: 'order' }, seg, h('p', { class: 'muted' }, 'Not traded.'));
  const text =
    order.mode === 'sell'
      ? order.amount
        ? `Sell everything above ${order.amount} in each network`
        : 'Sell everything'
      : `Buy until each network with a depot has ${order.amount}`;
  return h(
    'div',
    { class: 'order' },
    seg,
    h(
      'div',
      { class: 'stepper' },
      h('span', null, order.mode === 'sell' ? 'Keep' : 'Target'),
      h('button', { 'aria-label': 'Less', onclick: () => set({ ...order, amount: Math.max(0, order.amount - step) }) }, '−'),
      h('b', null, order.amount),
      h('button', { 'aria-label': 'More', onclick: () => set({ ...order, amount: order.amount + step }) }, '+'),
    ),
    h('p', { class: 'muted' }, `${text}.`),
  );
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
      ? h('p', null, `${plural(depots.length, 'trade depot')} can trade ${capacity} goods per season, after delivering contracts. Depots trade the goods in their own network.`)
      : h('div', { class: 'status warn' }, 'Build a trade depot to buy and sell. Orders below take effect once you have one.'),
    h('p', { class: 'muted' }, 'Prices follow supply and demand across the colony. Selling a lot pushes a price down next season; buying pushes it up.'),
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
        traded.map((t) => (t.amount > 0 ? ` Sold ${t.amount} last season.` : ` Bought ${-t.amount} last season.`)).join(''),
      ),
      orderControl(ctx, r),
    );
  });

  return h('div', { class: 'page' }, intro, contractsPanel(ctx, rerender), ...cards);
}
