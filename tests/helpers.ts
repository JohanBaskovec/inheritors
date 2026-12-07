import { newGame } from '../src/sim/mapgen';
import { DYNASTY } from '../src/data/dynasty';
import { TEST_HOUSES } from './houses';
import { startingOrders } from '../src/sim/market';
import { defaultLaws } from '../src/data/laws';
import { CONFIG } from '../src/data/config';
import { build, buildRoad, demolish, setOrder, upgrade, upgradeRoad } from '../src/sim/actions';
import { toIndex } from '../src/sim/hex';
import { newHouses } from '../src/sim/contracts';
import { newMarket } from '../src/sim/market';
import { newFaction, player } from '../src/sim/factions';
import type { GameState, Tile } from '../src/sim/state';
import { SAVE_VERSION } from '../src/sim/state';

export const at = (col: number, row: number) => toIndex({ col, row }, CONFIG.mapWidth);

/** An all-plains test map with the given rock and ice tiles and no buildings, all of it your land. */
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
    owner: 'varga',
    stock: {},
  }));
  const you = newFaction('varga', 'house', 'House Varga', '#ffb347', false, 0);
  you.credits = credits;
  you.population = population;
  you.influence = 5;
  you.orders = startingOrders();
  return {
    version: SAVE_VERSION,
    seed: 1,
    rngState: 1,
    playerId: 'varga',
    factions: { varga: you },
    turn: 0,
    planets: [{ id: 'home', name: 'Testworld', width, height }],
    market: newMarket(),
    houseDefs: TEST_HOUSES,
    houses: newHouses(TEST_HOUSES),
    contracts: [],
    offers: [],
    nextContractId: 1,
    width,
    height,
    tiles,
    goalReachedTurn: null,
    characters: [],
    nextCharId: 1,
    events: [],
    nextEventId: 1,
    chronicle: [],
    gameOver: null,
    laws: defaultLaws(),
    proposal: null,
    claims: [],
    grievances: [],
    schemeTurn: {},
    wars: [],
    nextWarId: 1,
    deals: [],
    nextDealId: 1,
    offersMade: {},
    truces: {},
    federation: ['varga'],
    relations: {},
    weave: { attitude: 0, memory: 0, initialForests: 0, lastChange: 0, pactUntil: 0, communedTurn: -99, biomass: 0, spores: 0, regard: {}, pacts: {}, touched: {}, calledTurn: -99 },
    spores: { colony: 0, touched: 0, masks: false, familyMasks: false },
    clans: [],
    mystery: { chapter: 0, since: 0, path: null, heart: null, ending: null, endingTurn: null },
    wild: [],
    threat: null,
    weaveLog: null,
  };
}

/** Shorthand for the player's faction record. */
export { player };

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

/** A real game with the fixed houses and family the tests name: House Varga, Mara's family, Okafor, Lindqvist, Sato and Demir. */
export function classicGame(seed: number, factionId = 'house'): GameState {
  return newGame(seed, factionId, { player: 'Varga', rivals: TEST_HOUSES, family: DYNASTY.sample });
}
