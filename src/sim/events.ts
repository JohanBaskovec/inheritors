import { affinity, leader } from './temper';
import { TEMPER } from '../data/houses';
import { houseDefs } from './houses';
import { player } from './factions';
import { ROBOTS } from '../data/undying';
import { mayLead, robotBlocked, robotCost } from './undying';
import { DYNASTY } from '../data/dynasty';
import { EVENTS, EVENT_DEFS, RANDOM_EVENT_CHANCE, type EventContext } from '../data/events';

import type { ActionResult } from './actions';
import { changeOpinion } from './contracts';
import { applyEffects, blocked } from './effects';
import { ageOf, charById, chronicle, effectiveSkills, findHeir, fullName } from './family';
import { stateRand } from './rng';
import type { Character, GameState, PendingEvent } from './state';

export function queueEvent(state: GameState, defId: string, ctx: EventContext, rand: () => number): PendingEvent {
  const card = EVENTS[defId].make(state, ctx, rand);
  const event: PendingEvent = { id: state.nextEventId++, defId, subjectId: ctx.subjectId ?? null, ...card };
  state.events.push(event);
  return event;
}

/** Sometimes adds one random event card. Returns whether it did. */
export function rollRandomEvent(state: GameState, rand: () => number): boolean {
  if (player(state).headId === null || rand() >= RANDOM_EVENT_CHANCE) return false;
  const open = new Set(state.events.map((e) => e.defId));
  const eligible: { id: string; weight: number; ctx: EventContext }[] = [];
  for (const def of EVENT_DEFS) {
    if (!def.weight || !def.pick || open.has(def.id)) continue;
    const ctx = def.pick(state, rand);
    if (ctx) eligible.push({ id: def.id, weight: def.weight, ctx });
  }
  if (!eligible.length) return false;
  let r = rand() * eligible.reduce((sum, e) => sum + e.weight, 0);
  const chosen = eligible.find((e) => (r -= e.weight) < 0) ?? eligible[eligible.length - 1];
  queueEvent(state, chosen.id, chosen.ctx, rand);
  return true;
}

/** How the other houses take to a new head. */
function reactions(state: GameState, heir: Character): { houseId: string; delta: number }[] {
  const s = effectiveSkills(heir);
  let base = Math.round((s.diplomacy - 5) / 2);
  const mods: Record<string, number> = { kind: 4, charismatic: 3, generous: 2, ruthless: -4, paranoid: -3, greedy: -2 };
  for (const t of heir.traits) base += mods[t] ?? 0;
  // Each house also weighs the new head's beliefs against its own head's.
  return houseDefs(state).map((h, k) => {
    const lean = affinity(heir.belief, leader(state, h.id)?.belief);
    return { houseId: h.id, delta: base + ((heir.id + k) % 3) - 1 + (lean > 0 ? TEMPER.sharedBelief : lean < 0 ? TEMPER.opposedBelief : 0) };
  });
}

function fateEvent(state: GameState, c: Character, succession?: PendingEvent['succession']): PendingEvent {
  const heir = succession ? charById(state, succession.heirId)! : null;
  const age = ageOf(c, state.turn);
  const text = heir
    ? `${fullName(state, c)} has died at ${age}. ${fullName(state, heir)}, ${ageOf(heir, state.turn)}, now leads the house. What becomes of ${c.name}?`
    : `${fullName(state, c)} has died at ${age}. What becomes of ${c.sex === 'f' ? 'her' : 'him'}?`;
  const event: PendingEvent = {
    id: state.nextEventId++,
    defId: 'fate',
    title: heir ? 'Succession' : `${c.name} has died`,
    text,
    subjectId: c.id,
    succession,
    choices: [
      {
        label: `Let ${c.sex === 'f' ? 'her' : 'him'} go`,
        effects: [
          { kind: 'fate', who: c.id, fate: 'gone' },
          { kind: 'note', text: 'Remembered in the chronicle' },
        ],
      },
      {
        label: 'Upload the mind',
        effects: [
          { kind: 'credits', amount: -DYNASTY.uploadCost },
          { kind: 'fate', who: c.id, fate: 'uploaded' },
          { kind: 'note', text: `Advises the house with half of ${c.sex === 'f' ? 'her' : 'his'} skills` },
        ],
      },
      ...robotChoices(state, c, !!heir),
    ],
  };
  state.events.push(event);
  return event;
}

function robotChoices(state: GameState, c: Character, wasHead: boolean): PendingEvent['choices'] {
  const cost = robotCost(state);
  const base = [
    { kind: 'credits' as const, amount: -cost.credits },
    { kind: 'goods' as const, resource: 'parts' as const, amount: -cost.parts },
  ];
  const locked = robotBlocked(state) ?? undefined;
  const choices: PendingEvent['choices'] = [];
  if (wasHead && mayLead(state)) {
    choices.push({
      label: 'A robot body, and keep the house',
      effects: [...base, { kind: 'fate', who: c.id, fate: 'robot', lead: true }, { kind: 'note', text: 'The heir must wait. Heirs resent the undying' }],
      locked,
    });
  }
  choices.push({
    label: wasHead ? 'A robot body; the heir leads' : 'A robot body',
    effects: [...base, { kind: 'fate', who: c.id, fate: 'robot' }, { kind: 'note', text: `Needs ${ROBOTS.partsPerSeason} machine part a season, or the body wears out` }],
    locked,
  });
  return choices;
}

/** Announces a family death, settles succession and asks what becomes of an adult. */
export function handleDeath(state: GameState, c: Character, news?: string[]) {
  const age = ageOf(c, state.turn);
  const line = `${fullName(state, c)} died at ${age}.`;
  chronicle(state, line);
  news?.push(line);
  if (c.id === player(state).headId) {
    const heir = findHeir(state, c.id);
    if (!heir) {
      state.gameOver = { turn: state.turn, reason: `${fullName(state, c)} died with no heir. The line has ended.` };
      chronicle(state, 'The family line has ended.');
      return;
    }
    player(state).headId = heir.id;
    const r = reactions(state, heir);
    for (const { houseId, delta } of r) changeOpinion(state, houseId, delta);
    chronicle(state, `${fullName(state, heir)} became head of the house at ${ageOf(heir, state.turn)}.`);
    news?.push(`${fullName(state, heir)} is the new head of the house.`);
    fateEvent(state, c, { heirId: heir.id, reactions: r });
  } else if (age >= DYNASTY.adultAge) {
    fateEvent(state, c);
  }
}

/** Why a choice can't be taken now, or null. */
export function choiceBlocked(state: GameState, eventId: number, choice: number): string | null {
  const e = state.events.find((x) => x.id === eventId);
  const c = e?.choices[choice];
  if (!e || !c) return 'That choice is no longer open';
  return c.locked ?? blocked(state, c.effects);
}

export function resolveEvent(state: GameState, eventId: number, choice: number): ActionResult {
  const error = choiceBlocked(state, eventId, choice);
  if (error) return { ok: false, error };
  const next = structuredClone(state);
  const event = next.events.find((x) => x.id === eventId)!;
  next.events = next.events.filter((x) => x.id !== eventId);
  const aliveBefore = new Set(next.characters.filter((c) => c.household === next.playerId && c.died === null).map((c) => c.id));
  applyEffects(next, event.choices[choice].effects);
  for (const c of next.characters) {
    if (aliveBefore.has(c.id) && c.died !== null) handleDeath(next, c);
  }
  return { ok: true, state: next };
}

/** Why a match can't be sought for this character now, or null. */
export function canSeekMatch(state: GameState, charId: number): string | null {
  const c = charById(state, charId);
  if (!c || c.died !== null || c.household !== state.playerId) return 'Not a living member of the family';
  if (c.spouse !== null && charById(state, c.spouse)?.died === null) return 'Already married';
  const age = ageOf(c, state.turn);
  if (age < 18) return 'Too young to marry';
  if (age > 60 && c.fate !== 'robot') return 'Past the age of matches';
  if (state.events.some((e) => e.defId === 'proposal')) return 'A proposal is already waiting for an answer';
  if (player(state).credits < MATCHMAKER_FEE) return `The matchmaker charges ${MATCHMAKER_FEE} credits`;
  return null;
}

export const MATCHMAKER_FEE = 20;

/** Pays a matchmaker, who brings a proposal from the house that likes you best. */
export function seekMatch(state: GameState, charId: number): ActionResult {
  const error = canSeekMatch(state, charId);
  if (error) return { ok: false, error };
  const next = structuredClone(state);
  player(next).credits -= MATCHMAKER_FEE;
  const rand = stateRand(next);
  const ranked = [...houseDefs(state)].sort((a, b) => (next.houses[b.id]?.opinion ?? 0) - (next.houses[a.id]?.opinion ?? 0) || rand() - 0.5);
  queueEvent(next, 'proposal', { subjectId: charId, houseId: ranked[0].id }, rand);
  return { ok: true, state: next };
}
