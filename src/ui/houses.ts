import { HOUSES, HOUSE_BY_ID, lawPreference } from '../data/houses';
import { LAWS } from '../data/laws';
import { POLITICS } from '../data/politics';
import { TRAITS } from '../data/traits';
import { SCHEMES } from '../data/schemes';
import { canPropose, motionTitle, nextSession } from '../sim/council';
import { canScheme, schemeOdds } from '../sim/schemes';
import { charById, fullName, ageOf } from '../sim/family';
import { influenceIncome, playerSeats, rivalHead, rivalSeats } from '../sim/rivals';
import { dateLabel, type GameState } from '../sim/state';
import { h } from './dom';
import { signed } from './format';
import { portrait } from './portrait';

export function opinionWord(n: number): string {
  if (n >= 40) return 'friendly';
  if (n >= 10) return 'warm';
  if (n > -10) return 'neutral';
  if (n > -40) return 'cold';
  return 'hostile';
}

function wealthWord(w: number): string {
  if (w >= 4000) return 'flush';
  if (w >= 2500) return 'rich';
  if (w >= 1200) return 'steady';
  if (w >= 400) return 'tight';
  return 'poor';
}

export interface HouseActions {
  onPropose(lawId: string, option: string): void;
  onOpenHouse(houseId: string): void;
  onOpenCharacter(id: number): void;
  onShowOnMap(index: number): void;
  onScheme(schemeId: string, houseId: string): void;
}

export function housesView(state: GameState, actions: HouseActions): HTMLElement {
  const seats = playerSeats(state);
  const total = seats + HOUSES.reduce((sum, h) => sum + rivalSeats(state, h.id), 0);
  const council = h(
    'section',
    { class: 'panel' },
    h('h2', null, 'Council'),
    h(
      'div',
      { class: 'stats' },
      stat(`${seats}/${total}`, 'your seats'),
      stat(`${state.influence}`, `influence (+${influenceIncome(state)})`),
      stat(dateLabel(nextSession(state.turn)).split(',')[0], `next session, ${dateLabel(nextSession(state.turn)).split(', ')[1]}`),
    ),
    h(
      'p',
      { class: 'muted' },
      `Seats come from credits, buildings and halls. Every spring the council votes on one law. Proposing a change costs ${POLITICS.proposeCost} influence; lobbying wavering houses during a vote costs ${POLITICS.lobbyCost}.`,
    ),
    state.proposal ? h('div', { class: 'status new' }, `Your motion at the next session: ${motionTitle(state.proposal.lawId, state.proposal.option)}.`) : null,
    ...LAWS.map((law) => {
      const current = law.options.find((o) => o.id === state.laws[law.id])!;
      return h(
        'div',
        { class: 'law' },
        h('h3', null, law.name),
        h(
          'div',
          { class: 'seg' },
          ...law.options.map((o) => {
            const on = o.id === current.id;
            const why = on ? null : canPropose(state, law.id, o.id);
            return h(
              'button',
              { class: on ? 'on' : '', disabled: !on && !!why, title: why ?? o.effect, onclick: on ? null : () => actions.onPropose(law.id, o.id) },
              o.name,
            );
          }),
        ),
        h('p', { class: 'muted' }, current.effect, ' ', supporters(law.id, current.id)),
      );
    }),
  );

  const houses = h(
    'section',
    { class: 'panel' },
    h('h2', null, 'Houses'),
    h(
      'div',
      { class: 'people' },
      ...HOUSES.filter((x) => state.rivals[x.id]).map((house) => {
        const lead = rivalHead(state, house.id);
        const o = state.houses[house.id]?.opinion ?? 0;
        return h(
          'button',
          { class: 'person', onclick: () => actions.onOpenHouse(house.id) },
          lead ? portrait(state, lead, 48) : null,
          h(
            'span',
            { class: 'who' },
            h('b', { style: `color:${house.color}` }, house.name),
            h('small', { class: 'muted' }, `${house.agenda} · ${plural(rivalSeats(state, house.id), 'seat')} · ${state.rivals[house.id].troops} troops`),
          ),
          h('span', { class: `traits ${o <= -10 ? 'down' : o >= 10 ? 'up' : 'muted'}` }, `${opinionWord(o)} ${signed(o)}`),
        );
      }),
    ),
  );
  return h('div', { class: 'page' }, council, houses);
}

const plural = (n: number, w: string) => `${n} ${n === 1 ? w : `${w}s`}`;

function supporters(lawId: string, option: string): string {
  const fans = HOUSES.filter((x) => lawPreference(x, lawId, option) > 0).map((x) => x.name.replace('House ', ''));
  const foes = HOUSES.filter((x) => lawPreference(x, lawId, option) < 0).map((x) => x.name.replace('House ', ''));
  return [fans.length ? `Backed by ${fans.join(', ')}.` : '', foes.length ? `Opposed by ${foes.join(', ')}.` : ''].join(' ');
}

function stat(value: string, label: string) {
  return h('div', { class: 'stat' }, h('b', null, value), h('span', null, label));
}

/** A rival house's card: its head and heir, what it wants, how it sees you. */
export function houseCard(state: GameState, houseId: string, actions: HouseActions & { onClose(): void }): HTMLElement {
  const house = HOUSE_BY_ID[houseId];
  const r = state.rivals[houseId];
  const lead = charById(state, r.headId);
  const heir = charById(state, r.heirId);
  const o = state.houses[houseId]?.opinion ?? 0;
  const wants = LAWS.flatMap((law) =>
    law.options.filter((op) => lawPreference(house, law.id, op.id) > 0).map((op) => `${law.name}: ${op.name.toLowerCase()}`),
  );
  const contracts = state.contracts.filter((c) => c.houseId === houseId).length;
  const member = (c: typeof lead, role: string) =>
    c
      ? h(
          'button',
          { class: 'person', onclick: () => actions.onOpenCharacter(c.id) },
          portrait(state, c, 48),
          h('span', { class: 'who' }, h('b', null, fullName(state, c)), h('small', { class: 'muted' }, `${role} · ${ageOf(c, state.turn)}`)),
          h('span', { class: 'traits muted' }, c.traits.map((t) => TRAITS[t]?.name ?? t).join(', ')),
        )
      : null;
  return h(
    'div',
    { class: 'card' },
    h(
      'div',
      { class: 'body' },
      h('h1', { style: `color:${house.color}` }, house.name),
      h('p', { class: 'muted' }, `${house.agenda}. ${house.agendaText}`),
      h(
        'div',
        { class: 'stats' },
        stat(`${opinionWord(o)}`, `opinion ${signed(o)}`),
        stat(`${rivalSeats(state, houseId)}`, 'council seats'),
        stat(`${r.troops}`, 'troops'),
        stat(wealthWord(r.wealth), 'treasury'),
      ),
      h('h3', null, 'Family'),
      h('div', { class: 'people' }, member(lead, 'Head of the house'), member(heir, 'Heir')),
      h('h3', null, 'Wants'),
      wants.length ? h('ul', { class: 'plain' }, ...wants.map((w) => h('li', null, w))) : h('p', null, 'Nothing in particular.'),
      h('p', { class: 'muted' }, `Trades in ${house.wants.join(', ')}. ${contracts ? `${plural(contracts, 'contract')} with you.` : 'No contracts with you.'}`),
      state.claims.includes(houseId) ? h('div', { class: 'status ok' }, `You hold a claim on ${house.name}: a just cause for war.`) : null,
      state.grievances.includes(houseId) ? h('div', { class: 'status warn' }, `${house.name} holds a claim on you.`) : null,
      h('h3', null, 'Schemes'),
      h(
        'div',
        { class: 'options' },
        ...SCHEMES.map((sc) => {
          const odds = schemeOdds(state, sc.id, houseId);
          const cost = [sc.credits ? `${sc.credits} cr` : '', sc.influence ? `${sc.influence} influence` : ''].filter(Boolean).join(' · ');
          const chances = odds.success >= 100 ? 'Always works' : `${odds.success}% to work · ${odds.discovery}–${odds.discoveryOnFailure}% to be found out`;
          const why = canScheme(state, sc.id, houseId);
          return h(
            'button',
            { class: 'option', disabled: !!why, onclick: () => actions.onScheme(sc.id, houseId) },
            h('span', { class: 'name' }, sc.name),
            h('span', { class: 'cost' }, cost),
            h('span', { class: 'detail' }, `${sc.description} ${chances}.`),
            why ? h('span', { class: 'why' }, why) : null,
          );
        }),
      ),
      r.scandal ? h('div', { class: 'status warn' }, `Disgraced by scandal: one seat fewer for ${plural(r.scandal, 'season')}.`) : null,
    ),
    h(
      'div',
      { class: 'foot' },
      h('button', { onclick: actions.onClose }, 'Close'),
      r.holdings.length ? h('button', { onclick: () => actions.onShowOnMap(r.holdings[0].index) }, 'Show on map') : null,
    ),
  );
}
