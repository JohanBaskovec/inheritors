import { houseDef } from '../sim/houses';
import { player } from '../sim/factions';
import { CONTRACTS } from '../data/contracts';

import { RESOURCES } from '../data/resources';
import { acceptOffer, cancelContract, cancelFee, declineOffer } from '../sim/contracts';
import { tradePrice } from '../sim/market';
import type { Contract, ContractOffer } from '../sim/state';
import type { Ctx } from './context';
import { h } from './dom';
import { plural } from './format';

function terms(c: Contract, marketPrice: number): string {
  const good = RESOURCES[c.resource].name.toLowerCase();
  const verb = c.kind === 'supply' ? 'Deliver' : 'Receive';
  const vs = marketPrice ? ` (market ${marketPrice})` : '';
  return `${verb} ${c.amount} ${good} each season at ${c.price} credits${vs}.`;
}

function opinion(ctx: Ctx, houseId: string): string {
  const o = ctx.state().houses[houseId]?.opinion ?? 0;
  return o > 20 ? 'friendly' : o < -20 ? 'hostile' : o > 0 ? 'warm' : o < 0 ? 'cool' : 'neutral';
}

/** What you made, used and hold of the good, so the offer can be judged. */
function yourNumbers(ctx: Ctx, c: Contract): string {
  const state = ctx.state();
  const r = player(state).lastReport;
  const good = RESOURCES[c.resource].name.toLowerCase();
  const held = state.tiles.reduce((sum, t) => sum + (t.stock[c.resource] ?? 0), 0);
  const made = r?.produced[c.resource] ?? 0;
  const used = r?.consumed[c.resource] ?? 0;
  return `Last season you made ${made} ${good} and used ${used}; you hold ${held}.`;
}

function offerCard(ctx: Ctx, o: ContractOffer): HTMLElement {
  const state = ctx.state();
  const house = houseDef(state, o.houseId);
  const left = o.expiresTurn - state.turn;
  const penalty = Math.ceil(o.price * CONTRACTS.shortfallPenalty);
  return h(
    'div',
    { class: 'contract offer' },
    h('div', { class: 'contract-head' }, h('b', null, house.name), h('span', { class: 'muted' }, `${opinion(ctx, o.houseId)} · offer open ${plural(left, 'season')}`)),
    h('p', null, terms(o, tradePrice(state.market, o.resource)), ` For ${plural(o.seasons, 'season')}.`),
    h('p', { class: 'muted' }, yourNumbers(ctx, o)),
    h(
      'p',
      { class: 'muted' },
      o.kind === 'supply'
        ? `Delivered through your trade depots after the season's work, before your sell orders. Each unit short costs ${penalty} credits and ${house.name}'s goodwill.`
        : `Arrives at your trade depots at the start of the season, before your buy orders, in time to use. Each unit you can't take costs ${penalty} credits and goodwill.`,
    ),
    h(
      'div',
      { class: 'actions' },
      h('button', { onclick: () => ctx.apply(declineOffer(ctx.state(), o.id)) }, 'Decline'),
      h('button', { class: 'primary', onclick: () => ctx.apply(acceptOffer(ctx.state(), o.id)) }, 'Accept'),
    ),
  );
}

function activeCard(ctx: Ctx, c: Contract, confirming: boolean, setConfirm: (id: number | null) => void): HTMLElement {
  const state = ctx.state();
  const house = houseDef(state, c.houseId);
  const last = player(state).lastReport?.contracts.find((r) => r.id === c.id);
  const fee = cancelFee(c);
  return h(
    'div',
    { class: 'contract' },
    h('div', { class: 'contract-head' }, h('b', null, house.name), h('span', { class: 'muted' }, `${plural(c.seasonsLeft, 'season')} left`)),
    h('p', null, terms(c, tradePrice(state.market, c.resource))),
    last
      ? h(
          'p',
          { class: last.moved < last.due ? 'warn' : 'muted' },
          `Last season: ${last.moved} of ${last.due}${last.penalty ? `, penalty ${last.penalty} credits` : ''}.`,
        )
      : null,
    confirming
      ? h(
          'div',
          null,
          h('div', { class: 'status warn' }, `Cancel? It costs ${fee} credits and ${house.name}'s goodwill.`),
          h(
            'div',
            { class: 'actions' },
            h('button', { onclick: () => setConfirm(null) }, 'Keep it'),
            h('button', { class: 'danger', onclick: () => ctx.apply(cancelContract(ctx.state(), c.id)) }, `Cancel (−${fee} cr)`),
          ),
        )
      : h('div', { class: 'actions' }, h('button', { class: 'danger', onclick: () => setConfirm(c.id) }, 'Cancel contract')),
  );
}

let confirmId: number | null = null;

export function contractsPanel(ctx: Ctx, rerender: () => void): HTMLElement {
  const state = ctx.state();
  const setConfirm = (id: number | null) => {
    confirmId = id;
    rerender();
  };
  const empty = !state.offers.length && !state.contracts.length;
  return h(
    'section',
    { class: 'panel' },
    h('h2', null, 'Contracts'),
    empty
      ? h('p', { class: 'muted' }, 'Other founding houses will offer fixed-price deals here: steady income, but breaking them costs money and goodwill.')
      : null,
    state.offers.length ? h('h3', null, 'Offers') : null,
    ...state.offers.map((o) => offerCard(ctx, o)),
    state.contracts.length ? h('h3', null, 'Active') : null,
    ...state.contracts.map((c) => activeCard(ctx, c, confirmId === c.id, setConfirm)),
  );
}
