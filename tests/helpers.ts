import { CONFIG } from '../src/data/config';
import type { GameState, Tile } from '../src/sim/state';
import { SAVE_VERSION } from '../src/sim/state';

/** An all-plains test map with the given rock tiles and no buildings. */
export function blankState(rock: number[] = [], credits = 1000): GameState {
  const width = CONFIG.mapWidth;
  const height = CONFIG.mapHeight;
  const tiles: Tile[] = Array.from({ length: width * height }, (_, i) => ({
    terrain: rock.includes(i) ? 'rock' : 'plains',
    building: null,
    road: false,
    stock: {},
  }));
  return {
    version: SAVE_VERSION,
    seed: 1,
    factionId: 'house',
    turn: 0,
    credits,
    width,
    height,
    tiles,
    landingSite: 0,
    builtThisTurn: [],
    status: {},
    lastReport: null,
    goalReachedTurn: null,
  };
}
