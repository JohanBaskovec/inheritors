import { newWeave } from '../sim/weave';
import { defaultLaws } from '../data/laws';
import { POLITICS } from '../data/politics';
import { newRivals } from '../sim/rivals';
import { newClans } from '../sim/clans';
import { newMystery } from '../sim/mystery';
import { FACTIONS } from '../data/factions';
import { newFamily } from '../sim/dynasty';
import { chronicle, fullName, head } from '../sim/family';
import { stateRand } from '../sim/rng';
import { newHouses } from '../sim/contracts';
import { newMarket } from '../sim/market';
import { SAVE_VERSION, type GameState } from '../sim/state';

/**
 * Brings an old save up to the current version, one step at a time. Add a
 * step whenever GameState changes shape, so saves from earlier builds keep working.
 */
// eslint-disable-next-line @typescript-eslint/no-explicit-any
export function migrate(save: any): GameState | null {
  if (typeof save?.version !== 'number' || save.version > SAVE_VERSION) return null;
  if (save.version === 1) {
    // Phase 1: colonists, automation tiers and the dynamic market.
    const faction = FACTIONS[save.factionId] ?? FACTIONS.house;
    for (const t of save.tiles) t.tier = 'manual';
    save.rngState = (save.seed ^ 0x9e3779b9) >>> 0;
    save.population = faction.startingPopulation;
    save.mood = 60;
    save.pollution = 0;
    save.market = newMarket();
    const food = save.tiles[save.landingSite].stock;
    food.food = (food.food ?? 0) + (faction.startingStock.food ?? 0);
    save.lastReport = null;
    save.version = 2;
  }
  if (save.version === 2) {
    // Logistics and contracts: roads get a kind, houses remember you.
    for (const t of save.tiles) t.road = t.road ? 'road' : null;
    save.houses = newHouses();
    save.contracts = [];
    save.offers = [];
    save.nextContractId = 1;
    save.lastReport = null;
    save.version = 3;
  }
  if (save.version === 3) {
    // Phase 2: the dynasty, event cards and the chronicle.
    save.characters = [];
    save.headId = null;
    save.nextCharId = 1;
    save.events = [];
    save.nextEventId = 1;
    save.chronicle = [];
    save.gameOver = null;
    newFamily(save, stateRand(save));
    chronicle(save, `${fullName(save, head(save)!)} took charge of the house.`);
    save.lastReport = null;
    save.version = 4;
  }
  if (save.version === 4) {
    // Phase 3: rival houses on the map, influence and the council.
    for (const t of save.tiles) t.owner = null;
    save.laws = defaultLaws();
    save.influence = POLITICS.startingInfluence;
    save.proposal = null;
    newRivals(save, stateRand(save));
    save.lastReport = null;
    save.version = 5;
  }
  if (save.version === 5) {
    // Schemes and claims.
    save.claims = [];
    save.grievances = [];
    save.schemeTurn = {};
    save.version = 6;
  }
  if (save.version === 6) {
    // Armies and wars.
    save.army = { troops: 0, drones: 0, commanderId: null, target: null, siege: 0 };
    save.wars = [];
    save.truces = {};
    save.version = 7;
  }
  if (save.version === 7) {
    // The Weave: forests on free ground, and two new goods on the market.
    newWeave(save);
    const fresh = newMarket();
    for (const r of ['biomass', 'medicine'] as const) {
      save.market.prices[r] = fresh.prices[r];
      save.market.history[r] = fresh.history[r];
      save.market.supply[r] = 1;
      save.market.demand[r] = 1;
      save.market.orders[r] = { mode: 'hold', amount: 0 };
    }
    save.lastReport = null;
    save.version = 8;
  }
  if (save.version === 8) {
    // Spores, the Touched and communion.
    save.weave.pactUntil = 0;
    save.weave.communedTurn = -99;
    save.spores = { colony: 0, touched: 0, masks: false, familyMasks: false };
    save.version = 9;
  }
  if (save.version === 9) {
    // Native clans in the forests.
    newClans(save, stateRand(save));
    save.lastReport = null;
    save.version = 10;
  }
  if (save.version === 10) {
    // Robot bodies and the rights of the undying.
    save.laws.undying = 'full';
    save.version = 11;
  }
  if (save.version === 11) {
    // The mystery of the Weave.
    save.mystery = newMystery();
    save.version = 12;
  }
  if (save.version === 12) {
    // Playing the Weave.
    save.wild = [];
    save.threat = null;
    save.weaveLog = null;
    save.version = 13;
  }
  return save as GameState;
}
