import { defaultLaws } from '../src/data/laws';
import { CONFIG } from '../src/data/config';
import { build, buildRoad, demolish, setOrder, upgrade, upgradeRoad } from '../src/sim/actions';
import { toIndex } from '../src/sim/hex';
import { newHouses } from '../src/sim/contracts';
import { newMarket } from '../src/sim/market';
import type { GameState, Tile } from '../src/sim/state';
import { SAVE_VERSION } from '../src/sim/state';

export const at = (col: number, row: number) => toIndex({ col, row }, CONFIG.mapWidth);

/** An all-plains test map with the given rock and ice tiles and no buildings. */
export function blankState(
  opts: { rock?: number[]; ice?: number[]; credits?: number; population?: number } = {},
): GameState {
  const { rock = [], ice = [], credits = 1000, population = 20 } = opts;
  const width = CONFIG.mapWidth;
  const height = CONFIG.mapHeight;
  const tiles: Tile[] = Array.from({ length: width * height }, (_, i) => ({
    terrain: rock.includes(i) ? 'rock' : ice.includes(i) ? 'ice' : 'plains',
    building: null,
    tier: 'manual',
    road: null,
    owner: null,
    stock: {},
  }));
  return {
    version: SAVE_VERSION,
    seed: 1,
    rngState: 1,
    factionId: 'house',
    turn: 0,
    credits,
    population,
    mood: 60,
    pollution: 0,
    market: newMarket(),
    houses: newHouses(),
    contracts: [],
    offers: [],
    nextContractId: 1,
    width,
    height,
    tiles,
    landingSite: 0,
    builtThisTurn: [],
    status: {},
    lastReport: null,
    goalReachedTurn: null,
    characters: [],
    headId: null,
    nextCharId: 1,
    events: [],
    nextEventId: 1,
    chronicle: [],
    gameOver: null,
    rivals: {},
    laws: defaultLaws(),
    influence: 5,
    proposal: null,
    claims: [],
    grievances: [],
    schemeTurn: {},
    army: { troops: 0, drones: 0, commanderId: null, target: null, siege: 0 },
    wars: [],
    truces: {},
    weave: { attitude: 0, memory: 0, initialForests: 0, lastChange: 0, pactUntil: 0, communedTurn: -99 },
    spores: { colony: 0, touched: 0, masks: false, familyMasks: false },
    clans: [],
    mystery: { chapter: 0, since: 0, path: null, heart: null, ending: null, endingTurn: null },
    wild: [],
    threat: null,
    weaveLog: null,
  };
}

type Step = (s: GameState) => ReturnType<typeof build>;

export function apply(state: GameState, ...steps: Step[]): GameState {
  for (const step of steps) {
    const r = step(state);
    if (!r.ok) throw new Error(r.error);
    state = r.state;
  }
  return state;
}

export { build, buildRoad, demolish, setOrder, upgrade, upgradeRoad };
