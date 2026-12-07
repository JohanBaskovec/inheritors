import { CLANS, NATIVES, VAEL_WAY_BY_ID } from '../data/clans';
import { ageOf, livingFamily } from '../sim/family';
import { portrait } from './portrait';
import type { ActionResult } from '../sim/actions';
import {
  ally,
  canAlly,
  canDisplace,
  canGift,
  canHire,
  canProtect,
  canTrade,
  displace,
  gift,
  hire,
  clanAggression,
  clanOpinion,
  livingClans,
  maxHire,
  warriors,
  wayOf,
  setProtected,
  setTrade,
  tradeCost,
} from '../sim/clans';
import type { Clan, GameState } from '../sim/state';
import { h } from './dom';
import { signed } from './format';
import { opinionWord } from './houses';

function option(name: string, cost: string, detail: string, why: string | null, onclick: () => void, danger = false) {
  return h(
    'button',
    { class: danger ? 'option danger' : 'option', disabled: !!why, onclick },
    h('span', { class: 'name' }, name),
    h('span', { class: 'cost' }, cost),
    h('span', { class: 'detail' }, detail),
    why ? h('span', { class: 'why' }, why) : null,
  );
}

function standing(c: Clan): string {
  const parts = [c.allied ? 'allies' : null, c.protected ? 'under your protection' : null, c.trade ? 'trading' : null, c.hired ? `${c.hired} working for you` : null];
  return parts.filter(Boolean).join(' · ') || 'no ties';
}

/** A native clan: who they are, how they see you, and what you can do. */
export function clanCard(state: GameState, c: Clan, apply: (r: ActionResult) => void, onShowOnMap?: (index: number) => void, onOpenCharacter?: (id: number) => void): HTMLElement {
  const id = c.id;
  const way = wayOf(state, c);
  const family = livingFamily(state, c.id).sort((a, b) => a.born - b.born);
  const feelings = Object.values(state.factions)
    .filter((f) => f.id !== state.playerId && f.kind === 'house' && !f.gone)
    .map((f) => ({ f, o: clanOpinion(c, state, f.id) }))
    .filter((x) => Math.abs(x.o) >= 15)
    .map((x) => `${x.o > 0 ? 'friendly with' : 'hostile to'} ${x.f.name}`);
  return h(
    'div',
    { class: onShowOnMap ? 'clan-card' : 'clan-card bare' },
    onShowOnMap ? h('div', { class: 'clan-head' }, h('b', null, c.name), h('span', { class: 'muted' }, `${opinionWord(c.opinion)} (${signed(Math.round(c.opinion))})`)) : null,
    h(
      'p',
      { class: 'muted' },
      `${c.people} ${NATIVES.plural}, ${warriors(c)} of them warriors, led by ${c.leader}.${onShowOnMap ? '' : ` Opinion of you: ${opinionWord(c.opinion)} (${signed(Math.round(c.opinion))}).`} ${standing(c)[0].toUpperCase()}${standing(c).slice(1)}.`,
    ),
    h('p', null, h('b', null, `${way.name}. `), h('span', { class: 'muted' }, `${way.text} Under ${c.leader} the clan is ${clanAggression(state, c) >= 0.5 ? 'quick to fight' : clanAggression(state, c) >= 0.25 ? 'ready to defend itself' : 'peaceable'}.${feelings.length ? ` It is ${feelings.join(', ')}.` : ''}`)),
    onOpenCharacter && family.length
      ? h(
          'div',
          { class: 'people' },
          ...family.map((p) =>
            h(
              'button',
              { class: 'person', onclick: () => onOpenCharacter(p.id) },
              portrait(state, p, 40),
              h('span', { class: 'who' }, h('b', null, p.name), h('small', { class: 'muted' }, `${p.id === c.headId ? 'Leader' : 'Kin'} · ${ageOf(p, state.turn)} · ${VAEL_WAY_BY_ID[p.belief ?? '']?.name.toLowerCase() ?? ''}`)),
            ),
          ),
        )
      : null,
    h(
      'div',
      { class: 'options' },
      option('Send gifts', `${CLANS.giftCost} cr`, `Opinion +${CLANS.giftOpinion}. Once a season.`, canGift(state, c), () => apply(gift(state, id))),
      c.trade
        ? option('Stop trading', '', 'End the seasonal exchange.', null, () => apply(setTrade(state, id, false)))
        : option(
            'Trade',
            `${tradeCost(state)} cr a season`,
            `Each season they bring ${CLANS.tradeBiomass} biomass and ${CLANS.tradeMedicine} medicine at ${Math.round(CLANS.tradePriceShare * 100)}% of market price. Opinion +${CLANS.tradeOpinion} a season.`,
            canTrade(c),
            () => apply(setTrade(state, id, true)),
          ),
      option(
        c.hired ? `Hire another (${c.hired} of ${maxHire(c)})` : 'Hire workers',
        `${CLANS.wage} cr a season each`,
        'They work without food or housing and take the forest jobs, sparing your colonists the spores. They leave if the clan turns against you.',
        canHire(c, 1),
        () => apply(hire(state, id, 1)),
      ),
      c.hired ? option('Send one home', '', 'One fewer worker.', null, () => apply(hire(state, id, -1))) : null,
      c.allied
        ? null
        : option(
            'Ally',
            '',
            `Their warriors (${Math.round(c.people * CLANS.allyStrength)} troops' worth) fight beside your army, and the Weave warms to you. Ends if their opinion falls below ${CLANS.allyKeep}.`,
            canAlly(state, c),
            () => apply(ally(state, id)),
          ),
      c.protected
        ? option('Lift protection', '', `Opinion −${CLANS.unprotectOpinion}. The Stewards will mind.`, null, () => apply(setProtected(state, id, false)))
        : option(
            'Protect the village',
            '',
            `Nothing of yours will be built, paved or cleared next to it. Opinion +${CLANS.protectOpinion}, then a little more each season; the Weave and the Stewards approve.`,
            canProtect(state, c),
            () => apply(setProtected(state, id, true)),
          ),
      option(
        'Drive them out',
        `${CLANS.displaceTroops} troops`,
        `Take the village and its stores. The forest there is cut down, the Weave loses ${CLANS.displaceWeave} and never forgets, and every other clan turns against you.`,
        canDisplace(state, c),
        () => apply(displace(state, id)),
        true,
      ),
    ),
    onShowOnMap ? h('div', { class: 'actions' }, h('button', { onclick: () => onShowOnMap(c.village) }, 'Show on map')) : null,
  );
}

export function clansPanel(state: GameState, apply: (r: ActionResult) => void, onShowOnMap: (index: number) => void, onOpenCharacter?: (id: number) => void): HTMLElement | null {
  const clans = livingClans(state);
  const gone = state.clans.filter((c) => c.gone);
  if (!clans.length && !gone.length) return null;
  return h(
    'section',
    { class: 'panel' },
    h('h2', null, 'Native clans'),
    h('p', { class: 'muted' }, `The ${NATIVES.plural} are ${NATIVES.look}. They have lived with the spores for millennia, and every one of them is Touched. They revere the Weave: what you do to its forest, they feel. Each clan lives as its leader believes: reverent, traders, wary or raiders; raiders and any clan that hates a house raid its stores.`),
    ...clans.map((c) => clanCard(state, c, apply, onShowOnMap, onOpenCharacter)),
    gone.length ? h('p', { class: 'muted' }, `Driven out: ${gone.map((c) => c.name).join(', ')}.`) : null,
  );
}
