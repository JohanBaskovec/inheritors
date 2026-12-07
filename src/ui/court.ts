import { COURT, JOBS } from '../data/court';
import { SKILLS } from '../data/traits';
import { candidates, courtiers, fairWage, loyaltyWord, openPosts, postName, postSkill, skillAt, wageBill, wageOf } from '../sim/court';
import { effectiveSkills, fullName } from '../sim/family';
import type { Character, GameState, Post } from '../sim/state';
import { h } from './dom';
import { portrait } from './portrait';

export interface CourtActions {
  onOpen: (id: number) => void;
  onAppoint: (id: number, post: Post) => void;
  onDismiss: (id: number) => void;
}

const skillName = (id: string) => SKILLS.find((s) => s.id === id)?.name.toLowerCase() ?? id;

/** "trade 14, industry 9": a person's two best skills. */
function strengths(c: Character): string {
  const s = effectiveSkills(c);
  return Object.entries(s)
    .sort((a, b) => b[1] - a[1])
    .slice(0, 2)
    .map(([k, v]) => `${skillName(k)} ${v}`)
    .join(', ');
}

function who(state: GameState, c: Character, note: string, actions: CourtActions) {
  return h(
    'button',
    { class: 'person', onclick: () => actions.onOpen(c.id) },
    portrait(state, c, 40),
    h('span', { class: 'who' }, h('b', null, fullName(state, c)), h('small', { class: 'muted' }, note)),
  );
}

/** The court: who holds which post, what they cost and how loyal they are; and who could be appointed. */
export function courtPanel(state: GameState, actions: CourtActions): HTMLElement {
  const fid = state.playerId;
  const held = courtiers(state, fid);
  const bill = wageBill(state, fid);
  const open = openPosts(state, fid);
  const free = candidates(state, fid);
  return h(
    'section',
    { class: 'panel court' },
    h('h2', null, 'Court'),
    h('p', { class: 'muted' }, held.length ? `${held.length} at court · wages ${bill} credits a season.` : 'No one holds a post yet. A strong court holds a house together under a weak head.'),
    ...held.map((c) => {
      const post = c.post!;
      const family = c.household === fid;
      const note = `${postName(state, post)} · ${skillName(postSkill(post))} ${skillAt(c, post)} · ${family ? 'family, unpaid' : `${wageOf(c, fid)} cr · ${loyaltyWord(c.loyalty)}`}`;
      return h(
        'div',
        { class: 'court-row' },
        who(state, c, note, actions),
        h('button', { class: 'small', onclick: () => actions.onDismiss(c.id) }, family ? 'Step down' : 'Dismiss'),
      );
    }),
    free.length ? h('h3', null, 'Free to serve') : null,
    ...free.map((c) => {
      const family = c.household === fid;
      const posts = [...open].sort((a, b) => skillAt(c, b) - skillAt(c, a));
      let choice = 0;
      const pick = h(
        'select',
        { 'aria-label': `Post for ${c.name}`, onchange: (e: Event) => (choice = Number((e.target as HTMLSelectElement).value)) },
        ...posts.map((p, i) => h('option', { value: String(i) }, `${postName(state, p)} · ${skillName(postSkill(p))} ${skillAt(c, p)}`)),
      );
      const note = `${strengths(c)} · ${family ? 'family, serves unpaid' : `asks ${fairWage(c)} cr a season`}`;
      return h(
        'div',
        { class: 'court-row' },
        who(state, c, note, actions),
        posts.length
          ? h('div', { class: 'court-pick' }, pick, h('button', { class: 'small primary', onclick: () => actions.onAppoint(c.id, posts[choice]) }, 'Appoint'))
          : null,
      );
    }),
    h(
      'p',
      { class: 'muted small' },
      `${JOBS.minister.name}s run an area on their own skill plus a third of the head's. ${JOBS.director.text} ${JOBS.governor.text} ${JOBS.envoy.text} ${JOBS.spy.text} Notables ask ${COURT.wageBase} credits plus ${COURT.wagePerSkill} per point of their best skill each season; a stingy or harsh house loses them, and other houses lure away the restless.`,
    ),
  );
}
