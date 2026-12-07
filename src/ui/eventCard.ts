import { houseDef } from '../sim/houses';
import { player } from '../sim/factions';

import { TRAITS } from '../data/traits';
import { describe } from '../sim/effects';
import { choiceBlocked } from '../sim/events';
import { ageOf, charById, fullName } from '../sim/family';
import type { GameState, PendingEvent } from '../sim/state';
import { h } from './dom';
import { signed } from './format';
import { portrait } from './portrait';

/** An event card: the situation, then each choice with everything it will do. */
export function eventCard(state: GameState, e: PendingEvent, onChoose: (choice: number) => void, waiting: number): HTMLElement {
  const subject = charById(state, e.subjectId);
  const heir = e.succession ? charById(state, e.succession.heirId) : undefined;
  return h(
    'div',
    { class: 'card event' },
    h(
      'div',
      { class: 'body' },
      waiting > 1 ? h('p', { class: 'muted' }, `${waiting} matters wait for you`) : null,
      h('h1', null, e.title),
      heir && subject
        ? h(
            'div',
            { class: 'succession' },
            h('div', null, portrait(state, subject, 64), h('small', { class: 'muted' }, subject.name)),
            h('span', { class: 'arrow' }, '→'),
            h('div', null, portrait(state, heir, 80), h('small', null, h('b', null, heir.name))),
          )
        : subject
          ? h('div', { class: 'event-portrait' }, portrait(state, subject, 72))
          : null,
      h('p', { class: 'lede' }, e.text),
      heir
        ? h(
            'div',
            null,
            h('h3', null, `${heir.name}, ${ageOf(heir, state.turn)}`),
            h('p', { class: 'muted' }, heir.traits.map((t) => TRAITS[t]?.name).join(', ') || 'No traits yet'),
            h('h3', null, 'The houses react'),
            h(
              'ul',
              { class: 'plain' },
              ...e.succession!.reactions.map((r) =>
                h('li', { class: r.delta < 0 ? 'down' : r.delta > 0 ? 'up' : '' }, `${houseDef(state, r.houseId)?.name ?? r.houseId}: opinion ${signed(r.delta)}`),
              ),
            ),
          )
        : null,
      e.council ? voteTable(state, e) : null,
      h(
        'div',
        { class: 'choices' },
        ...e.choices.map((c, k) => {
          const why = choiceBlocked(state, e.id, k);
          const lines = c.effects.map((x) => describe(state, x)).filter((x): x is string => !!x);
          return h(
            'button',
            { class: 'choice', disabled: !!why, onclick: () => onChoose(k) },
            h('b', null, c.label),
            lines.length ? h('small', null, lines.join(' · ')) : null,
            why ? h('small', { class: 'why' }, why) : null,
          );
        }),
      ),
    ),
  );
}

export function gameOverCard(state: GameState, onNew: () => void): HTMLElement {
  const founders = state.chronicle.slice(-8);
  return h(
    'div',
    { class: 'card' },
    h(
      'div',
      { class: 'body' },
      h('h1', null, player(state).kind === 'weave' ? 'The Weave is dying' : 'The line has ended'),
      h('p', { class: 'lede' }, state.gameOver?.reason ?? ''),
      h(
        'p',
        { class: 'muted' },
        player(state).kind === 'weave'
          ? `The Weave withstood the newcomers for ${Math.floor(state.turn / 4)} years.`
          : `The house lasted ${Math.floor(state.turn / 4)} years and ended with ${player(state).credits.toLocaleString()} credits.`,
      ),
      h('h3', null, 'Last pages of the chronicle'),
      h('ul', { class: 'plain' }, ...founders.map((c) => h('li', null, c.text))),
      ...state.characters
        .filter((c) => c.fate === 'uploaded')
        .slice(0, 1)
        .map((c) => h('p', { class: 'teal' }, `${fullName(state, c)} still hums in the archive, advising no one.`)),
    ),
    h('div', { class: 'foot' }, h('button', { class: 'primary', onclick: onNew }, 'New campaign')),
  );
}

function voteTable(state: GameState, e: PendingEvent) {
  const m = e.council!;
  const word = { for: 'For', against: 'Against', abstain: 'Abstains' };
  return h(
    'div',
    null,
    h('h3', null, 'How the houses lean'),
    h(
      'ul',
      { class: 'plain' },
      ...m.votes.map((v) => {
        const house = houseDef(state, v.houseId);
        return h(
          'li',
          null,
          h('b', { style: `color:${house.color}` }, house.name),
          ` · ${v.seats} ${v.seats === 1 ? 'seat' : 'seats'} · ${v.houseId === m.proposer ? 'proposer' : word[v.vote]}`,
          v.wavering && v.houseId !== m.proposer ? h('span', { class: 'muted' }, ' (wavering)') : null,
        );
      }),
      h('li', null, h('b', null, 'You'), ` · ${m.playerSeats} ${m.playerSeats === 1 ? 'seat' : 'seats'}`),
    ),
  );
}
