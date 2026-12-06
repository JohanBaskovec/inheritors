import type { GameState } from './state';

/**
 * Undo within a turn. Every action makes a new state and never changes the
 * old one, so undoing is going back to an earlier state.
 *
 * Only ending the turn commits what you did, with one exception: an action
 * that reveals something random (a scheme, a match, an event card's outcome)
 * can't be taken back, or you could look and choose again. Such an action
 * locks in everything before it.
 */
export interface UndoLog {
  turn: number;
  /** The state at the start of the turn, or just after the last locked-in action. */
  start: GameState;
  /** The state before each action since `start`, oldest first, with what the action was. */
  steps: { before: GameState; label: string }[];
  /** Changes made before the app was last reopened: no steps to undo, but a reset still takes them back. */
  dirty?: boolean;
}

/** Most actions remembered; older ones fold into the start. */
const MAX_STEPS = 60;

export function newLog(state: GameState): UndoLog {
  return { turn: state.turn, start: state, steps: [] };
}

/** Whether going from `prev` to `next` showed the player something left to chance. */
export function revealsChance(prev: GameState, next: GameState): boolean {
  if (prev.turn !== next.turn || prev.rngState !== next.rngState) return true;
  if (prev.events.length !== next.events.length) return true;
  return prev.events.some((e, k) => next.events[k]?.id !== e.id) || (!prev.gameOver && !!next.gameOver);
}

/** Records an action. Returns the new log, and whether it locked in earlier actions. */
export function record(log: UndoLog, prev: GameState, next: GameState, label: string): { log: UndoLog; locked: boolean } {
  if (revealsChance(prev, next)) return { log: newLog(next), locked: log.steps.length > 0 };
  const steps = [...log.steps, { before: prev, label }];
  if (steps.length <= MAX_STEPS) return { log: { ...log, steps }, locked: false };
  return { log: { ...log, start: steps[1].before, steps: steps.slice(1) }, locked: false };
}

/** Whether there is anything to reset. */
export function canReset(log: UndoLog, current: GameState): boolean {
  return current !== log.start && (log.steps.length > 0 || !!log.dirty);
}

export function canUndo(log: UndoLog): string | null {
  return log.steps.length ? log.steps[log.steps.length - 1].label : null;
}

/** Takes back the last action: the state before it, and the shorter log. */
export function undo(log: UndoLog): { state: GameState; log: UndoLog; label: string } | null {
  const last = log.steps[log.steps.length - 1];
  if (!last) return null;
  return { state: last.before, log: { ...log, steps: log.steps.slice(0, -1) }, label: last.label };
}

/**
 * Goes back to the start of the turn (or the last locked-in action). The
 * reset is itself an action, so Undo brings everything back.
 */
export function resetTurn(log: UndoLog, current: GameState): { state: GameState; log: UndoLog } | null {
  if (current === log.start || (!log.steps.length && !log.dirty)) return null;
  return { state: log.start, log: { ...log, steps: [...log.steps, { before: current, label: 'reset turn' }] } };
}
