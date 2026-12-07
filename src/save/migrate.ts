import { SAVE_VERSION, type GameState } from '../sim/state';

/**
 * Accepts a save only from the current version. Until the game is released,
 * old saves are discarded rather than migrated: bump SAVE_VERSION whenever
 * GameState changes shape.
 */
export function migrate(save: unknown): GameState | null {
  const s = save as Partial<GameState> | null;
  if (!s || s.version !== SAVE_VERSION) return null;
  return s as GameState;
}
