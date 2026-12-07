import { beliefOf } from '../sim/temper';
import { houseDef } from '../sim/houses';
import { player } from '../sim/factions';
import { ROBOTS } from '../data/undying';
import { DYNASTY } from '../data/dynasty';
import { EDUCATION } from '../data/events';
import { NATIVES, VAEL_WAY_BY_ID } from '../data/clans';

import { SKILLS, TRAITS } from '../data/traits';
import { canSeekMatch, MATCHMAKER_FEE } from '../sim/events';
import {
  advisors,
  ageOf,
  charById,
  childrenOf,
  effectiveSkills,
  findHeir,
  fullName,
  head,
  houseEffects,
  livingFamily,
  playerHouseId,
} from '../sim/family';
import { dateLabel, type Character, type GameState } from '../sim/state';
import { h } from './dom';
import { portrait } from './portrait';
import { courtPanel, type CourtActions } from './court';
import { hasCourt, postName } from '../sim/court';

const pct = (f: number) => Math.round(Math.abs(f) * 100);

/** One line per thing the head of the house currently changes. */
export function headEffectLines(state: GameState): string[] {
  const e = houseEffects(state);
  const lines: string[] = [];
  if (e.buildFactor < 1) lines.push(`Buildings and roads ${pct(1 - e.buildFactor)}% cheaper`);
  if (e.sellFactor > 1) lines.push(`Market sales +${pct(e.sellFactor - 1)}%, purchases −${pct(1 - e.buyFactor)}%`);
  if (e.upgradeFactor < 1) lines.push(`Automation upgrades ${pct(1 - e.upgradeFactor)}% cheaper`);
  if (e.offerBonus > 0) lines.push(`Contract offers +${pct(e.offerBonus)}% more often`);
  if (e.mood) lines.push(`Colonist mood ${e.mood > 0 ? '+' : '−'}${Math.abs(e.mood)}`);
  return lines;
}

function traitChips(c: Character) {
  return h(
    'div',
    { class: 'chips' },
    ...(c.traits.length ? c.traits.map((t) => h('span', { class: 'chip', title: TRAITS[t]?.description }, TRAITS[t]?.name ?? t)) : [h('span', { class: 'muted' }, 'No traits')]),
  );
}

function subtitle(state: GameState, c: Character): string {
  const age = ageOf(c, c.died ?? state.turn);
  if (c.died !== null) return `${c.fate === 'uploaded' ? 'Uploaded mind' : 'Died'} at ${age}`;
  const bits = [c.fate === 'robot' ? `${age}, in a robot body` : `${age}`];
  bits.push((VAEL_WAY_BY_ID[c.belief ?? '']?.name ?? beliefOf(c).name).toLowerCase());
  if (c.id === player(state).headId) bits.push('head of the house');
  if (c.post && c.employer) bits.push(`${postName(state, c.post).toLowerCase()}${c.employer !== state.playerId ? ` for ${state.factions[c.employer]?.name}` : ''}`);
  const spouse = charById(state, c.spouse);
  if (spouse) bits.push(spouse.died === null ? `married to ${spouse.name}` : `widowed by ${spouse.name}`);
  if (c.education) bits.push(EDUCATION.find((e) => e.id === c.education)?.label.replace(/^An? /, '') ?? c.education);
  return bits.join(' · ');
}

function personRow(state: GameState, c: Character, onOpen: (id: number) => void, note?: string) {
  return h(
    'button',
    { class: 'person', onclick: () => onOpen(c.id) },
    portrait(state, c, 48),
    h('span', { class: 'who' }, h('b', null, fullName(state, c)), h('small', { class: 'muted' }, note ?? subtitle(state, c))),
    h('span', { class: 'traits muted' }, c.traits.map((t) => TRAITS[t]?.name).join(', ')),
  );
}

export function familyView(state: GameState, onOpen: (id: number) => void, court?: Omit<CourtActions, 'onOpen'>): HTMLElement {
  const lead = head(state);
  const heir = lead ? findHeir(state, lead.id) : null;
  const sections: HTMLElement[] = [];

  if (lead) {
    const skills = houseEffects(state).skills;
    const effects = headEffectLines(state);
    sections.push(
      h(
        'section',
        { class: 'panel' },
        h('h2', null, 'Head of the house'),
        h(
          'button',
          { class: 'head-card', onclick: () => onOpen(lead.id) },
          portrait(state, lead, 88),
          h('div', null, h('h3', null, fullName(state, lead)), h('p', { class: 'muted' }, subtitle(state, lead)), traitChips(lead)),
        ),
        skillBars(skills),
        advisors(state).length ? h('p', { class: 'muted' }, 'Skills include half of each uploaded ancestor’s.') : null,
        h('h3', null, 'Effect on the colony'),
        effects.length ? h('ul', { class: 'plain' }, ...effects.map((l) => h('li', null, l))) : h('p', { class: 'muted' }, 'None yet.'),
        h('p', { class: 'muted' }, heir ? `Heir: ${fullName(state, heir)}, ${ageOf(heir, state.turn)}.` : 'No heir! If the head dies, the line ends.'),
      ),
    );
  }

  if (lead && court && hasCourt(state, state.playerId)) sections.push(courtPanel(state, { ...court, onOpen }));

  const living = livingFamily(state).filter((c) => c.id !== player(state).headId).sort((a, b) => a.born - b.born);
  sections.push(
    h(
      'section',
      { class: 'panel' },
      h('h2', null, 'Family'),
      living.length ? h('div', { class: 'people' }, ...living.map((c) => personRow(state, c, onOpen))) : h('p', { class: 'muted' }, 'No one else is left.'),
      h('p', { class: 'muted' }, `Children come of age at ${DYNASTY.adultAge} and choose a teacher. Adults can marry into the other houses.`),
    ),
  );

  const dead = state.characters.filter((c) => c.household === state.playerId && c.died !== null).sort((a, b) => (b.died ?? 0) - (a.died ?? 0));
  if (dead.length) {
    sections.push(
      h(
        'section',
        { class: 'panel' },
        h('h2', null, 'Ancestors'),
        h('div', { class: 'people' }, ...dead.map((c) => personRow(state, c, onOpen))),
      ),
    );
  }

  sections.push(
    h(
      'section',
      { class: 'panel' },
      h('h2', null, 'Chronicle'),
      h(
        'ol',
        { class: 'chronicle' },
        ...[...state.chronicle].reverse().map((e) => h('li', null, h('small', { class: 'muted' }, dateLabel(e.turn)), h('span', null, e.text))),
      ),
    ),
  );
  return h('div', { class: 'page' }, ...sections);
}

function skillBars(skills: Record<string, number>) {
  return h(
    'div',
    { class: 'skills' },
    ...SKILLS.map((s) =>
      h(
        'div',
        { class: 'skill', title: s.effect },
        h('span', null, s.name),
        h('div', { class: 'bar' }, h('i', { style: `width:${Math.min(100, (skills[s.id] / DYNASTY.maxSkill) * 100)}%` })),
        h('b', null, skills[s.id]),
      ),
    ),
  );
}

/** A character's details, as an overlay card body. */
export function characterCard(
  state: GameState,
  id: number,
  actions: { onOpen: (id: number) => void; onMatch: (id: number) => void; onClose: () => void },
): HTMLElement {
  const c = charById(state, id)!;
  const link = (other: Character | undefined, note?: string) => (other ? personRow(state, other, actions.onOpen, note) : null);
  const parents = c.parents.map((p) => charById(state, p)).filter((x): x is Character => !!x);
  const spouse = charById(state, c.spouse);
  const kids = childrenOf(state, c.id);
  const clan = state.clans.find((x) => x.id === c.house);
  const house = c.house === playerHouseId(state) ? null : houseDef(state, c.house)?.name ?? (clan ? `${clan.name}, a ${NATIVES.name} clan` : c.house === 'colony' ? 'the colony' : c.house);
  const matchError = c.died === null ? canSeekMatch(state, c.id) : 'gone';
  const showMatch = c.died === null && c.household === state.playerId && matchError !== 'Already married' && matchError !== 'Too young to marry' && matchError !== 'Past the age of matches';
  return h(
    'div',
    { class: 'card' },
    h(
      'div',
      { class: 'body' },
      h(
        'div',
        { class: 'head-card' },
        portrait(state, c, 96),
        h('div', null, h('h1', null, fullName(state, c)), h('p', { class: 'muted' }, subtitle(state, c)), house ? h('p', { class: 'muted' }, `Born to ${house}`) : null),
      ),
      h('h3', null, 'Beliefs'),
      VAEL_WAY_BY_ID[c.belief ?? '']
        ? h('p', null, h('b', null, VAEL_WAY_BY_ID[c.belief!].name), h('span', { class: 'muted' }, ` · ${VAEL_WAY_BY_ID[c.belief!].text}`))
        : h('p', null, h('b', null, beliefOf(c).name), h('span', { class: 'muted' }, ` · ${beliefOf(c).text}${c.id === state.factions[c.household ?? '']?.headId ? ' The house follows this belief while they lead it.' : ''}`)),
      h('h3', null, 'Traits'),
      c.traits.length
        ? h('ul', { class: 'plain' }, ...c.traits.map((t) => h('li', null, h('b', null, TRAITS[t].name), h('span', { class: 'muted' }, ` · ${TRAITS[t].description}`))))
        : h('p', { class: 'muted' }, 'None'),
      h('h3', null, 'Skills'),
      skillBars(effectiveSkills(c)),
      c.fate === 'uploaded' ? h('p', { class: 'teal' }, 'Advises the head of the house with half of these skills.') : null,
      c.fate === 'robot' && c.died === null
        ? h('p', { class: 'muted' }, `Robot body, ${c.wear ?? 0}% worn. It takes ${ROBOTS.partsPerSeason} machine part a season; without parts it wears out ${ROBOTS.wearUnfed} times as fast, and fails at ${ROBOTS.failAt}%.`)
        : null,
      c.household === state.playerId && c.died === null && c.fate !== 'robot' && !c.traits.includes('touched') ? h('p', { class: 'muted' }, `Spore exposure: ${Math.round(c.exposure ?? 0)}%. At 100% they become Touched.`) : null,
      parents.length || spouse || kids.length ? h('h3', null, 'Family') : null,
      h(
        'div',
        { class: 'people' },
        ...parents.map((p) => link(p, `${p.sex === 'f' ? 'Mother' : 'Father'} · ${subtitle(state, p)}`)),
        link(spouse, spouse ? `${spouse.sex === 'f' ? 'Wife' : 'Husband'} · ${subtitle(state, spouse)}` : undefined),
        ...kids.map((k) => link(k, `${k.sex === 'f' ? 'Daughter' : 'Son'} · ${subtitle(state, k)}`)),
      ),
      showMatch && matchError ? h('p', { class: 'muted' }, matchError) : null,
      showMatch && !matchError ? h('p', { class: 'muted small' }, "A match can't be undone.") : null,
    ),
    h(
      'div',
      { class: 'foot' },
      h('button', { onclick: actions.onClose }, 'Close'),
      showMatch ? h('button', { class: 'primary', disabled: !!matchError, onclick: () => actions.onMatch(c.id) }, `Find a match · ${MATCHMAKER_FEE} cr`) : null,
    ),
  );
}
