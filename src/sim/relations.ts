import { affinity, leader } from './temper';
import type { GameState } from './state';

/**
 * How factions see each other. A house's opinion of you is kept in
 * `state.houses` (your own choices are yours to make); every other pair is
 * in `state.relations`, from −100 to 100, and between houses it leans with
 * how their heads' beliefs sit together.
 */

/** Two factions' ids as one key, the same either way round. */
export function pairKey(a: string, b: string): string {
  return a < b ? `${a}|${b}` : `${b}|${a}`;
}

/** What one faction thinks of another. */
export function opinion(state: GameState, from: string, to: string): number {
  if (to === state.playerId) return state.houses[from]?.opinion ?? 0;
  const lean = BELIEF_LEAN * affinity(leader(state, from)?.belief, leader(state, to)?.belief);
  return Math.max(-100, Math.min(100, (state.relations[`${from}>${to}`] ?? 0) + lean));
}

/** How far shared or opposed beliefs move one head's view of another's house. */
const BELIEF_LEAN = 15;

/** Changes what one faction thinks of another. */
export function shiftOpinion(state: GameState, from: string, to: string, delta: number) {
  if (from === to || !delta) return;
  if (to === state.playerId) {
    const h = (state.houses[from] ??= { opinion: 0 });
    h.opinion = Math.max(-100, Math.min(100, h.opinion + delta));
    return;
  }
  if (from === state.playerId) return;
  const key = `${from}>${to}`;
  state.relations[key] = Math.max(-100, Math.min(100, (state.relations[key] ?? 0) + delta));
}

/** Whether two factions are in a truce. */
export function inTruce(state: GameState, a: string, b: string): boolean {
  return (state.truces[pairKey(a, b)] ?? 0) > state.turn;
}

/** Relations drift back toward neutral, a little each season. */
export function relationsSeason(state: GameState) {
  for (const [k, v] of Object.entries(state.relations)) {
    const next = v > 0 ? Math.max(0, v - 1) : Math.min(0, v + 1);
    if (next) state.relations[k] = next;
    else delete state.relations[k];
  }
}
