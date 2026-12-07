import { AGENDA_BY_ID, AGENDAS, TEMPER, type Agenda } from '../data/houses';
import { charById, effectiveSkills } from './family';
import type { Character, GameState } from './state';

/**
 * A faction behaves as the people leading it do: what a house stands for,
 * how readily it arms and how readily it schemes all come from its head.
 */

/** What a character believes, as an agenda. */
export function beliefOf(c: Character | undefined): Agenda {
  return AGENDA_BY_ID[c?.belief ?? ''] ?? AGENDAS[0];
}

/** The head of a faction, if it has one. */
export function leader(state: GameState, fid: string): Character | undefined {
  return charById(state, state.factions[fid]?.headId ?? null);
}

/** What a house stands for: its head's belief. */
export function agendaOf(state: GameState, fid: string): Agenda {
  return beliefOf(leader(state, fid));
}

const clamp01 = (n: number) => Math.max(0, Math.min(1, n));

/** 0 to 1: how readily a character's house arms and goes to war under them. */
export function temperAggression(c: Character | undefined): number {
  if (!c) return 0.2;
  let a = beliefOf(c).aggression + effectiveSkills(c).war * TEMPER.perWar;
  for (const t of c.traits) a += TEMPER.aggression[t] ?? 0;
  return clamp01(a - 0.1);
}

/** 0 to 1: how readily a character's house schemes under them. */
export function temperCunning(c: Character | undefined): number {
  if (!c) return 0.2;
  let a = beliefOf(c).cunning + effectiveSkills(c).intrigue * TEMPER.perIntrigue;
  for (const t of c.traits) a += TEMPER.cunning[t] ?? 0;
  return clamp01(a - 0.1);
}

export function aggression(state: GameState, fid: string): number {
  return temperAggression(leader(state, fid));
}

export function cunning(state: GameState, fid: string): number {
  return temperCunning(leader(state, fid));
}

/** How two beliefs sit together: 1 shared, −1 opposed, 0 otherwise. */
export function affinity(a: string | undefined, b: string | undefined): number {
  if (!a || !b) return 0;
  if (a === b) return 1;
  return AGENDA_BY_ID[a]?.opposed.includes(b) || AGENDA_BY_ID[b]?.opposed.includes(a) ? -1 : 0;
}

/** A word for a temper, for the screens. */
export function temperWord(aggression: number, cunning: number): string {
  const war = aggression >= 0.55 ? 'warlike' : aggression >= 0.3 ? 'watchful' : 'peaceable';
  const plot = cunning >= 0.55 ? 'scheming' : cunning >= 0.3 ? 'guarded' : 'open';
  return `${war} and ${plot}`;
}
