import { BUILDING_LIST, BUILDINGS } from '../data/buildings';
import { COLONISTS } from '../data/colonists';
import { CONFIG } from '../data/config';
import { FACTIONS } from '../data/factions';
import { RESOURCES, RESOURCE_IDS, TRADE_IDS, type ResourceId } from '../data/resources';
import { tradePrice, updatePrices } from './market';
import { findNetworks } from './network';
import { housing, recipeAt } from './recipe';
import { rngNext } from './rng';
import type { BuildingStatus, GameState, SeasonReport, Stock, Trade } from './state';

const ORDER = new Map(BUILDING_LIST.map((b, i) => [b.id, i]));

function add(stock: Stock, res: ResourceId, n: number) {
  if (n) stock[res] = (stock[res] ?? 0) + n;
}

function lower(r: ResourceId) {
  return RESOURCES[r].name.toLowerCase();
}

function missing(pool: Stock, inputs: Stock): string | null {
  for (const res of RESOURCE_IDS) {
    const need = inputs[res] ?? 0;
    const have = pool[res] ?? 0;
    if (need > have) return `needs ${need} ${lower(res)}, has ${have}`;
  }
  return null;
}

/**
 * Runs one season and returns the new state; the input state is not changed.
 *
 * Order: crews are assigned (power and food first), each network runs its
 * buildings, colonists eat from any network, trade depots carry out market
 * orders, leftovers are stored, then the population and prices move.
 */
export function endTurn(state: GameState): GameState {
  const next = structuredClone(state);
  const faction = FACTIONS[next.factionId];
  const rand = () => {
    const [value, s] = rngNext(next.rngState);
    next.rngState = s;
    return value;
  };
  const status: Record<number, BuildingStatus> = {};
  const report: SeasonReport = {
    turn: state.turn,
    creditsBefore: state.credits,
    creditsAfter: state.credits,
    finished: [...state.builtThisTurn],
    produced: {},
    consumed: {},
    trades: [],
    wasted: {},
    stopped: [],
    prices: [],
    colonists: {
      before: state.population,
      after: state.population,
      born: 0,
      arrived: 0,
      left: 0,
      foodNeeded: 0,
      foodEaten: 0,
      workers: 0,
      employed: 0,
      striking: false,
      mood: state.mood,
      moodReasons: [],
    },
    pollution: 0,
    goalReachedThisSeason: false,
  };
  const stop = (i: number, reason: string) => {
    status[i] = { running: false, reason };
    report.stopped.push({ index: i, building: next.tiles[i].building!, reason });
  };
  const byOrder = (a: number, b: number) =>
    ORDER.get(next.tiles[a].building!)! - ORDER.get(next.tiles[b].building!)! || a - b;

  // 1. Crews. Unhappy colonists strike, so fewer of them work.
  const striking = next.mood < COLONISTS.strikeMood;
  const workers = striking ? Math.floor(next.population * COLONISTS.strikeWorkforce) : next.population;
  let employed = 0;
  const staffed = new Set<number>();
  const allBuildings = next.tiles.flatMap((t, i) => (t.building ? [i] : [])).sort(byOrder);
  for (const i of allBuildings) {
    const crew = recipeAt(next, i).crew;
    if (employed + crew <= workers) {
      employed += crew;
      staffed.add(i);
    } else if (crew > 0) {
      stop(i, `needs ${crew} crew, ${workers - employed} free`);
    }
  }

  // 2. Production, network by network.
  const networks = findNetworks(next);
  const pools: Stock[] = [];
  for (const { buildings } of networks) {
    const pool: Stock = {};
    for (const i of buildings) {
      for (const res of RESOURCE_IDS) add(pool, res, next.tiles[i].stock[res] ?? 0);
      next.tiles[i].stock = {};
    }
    pools.push(pool);
    for (const i of [...buildings].sort(byOrder)) {
      if (!staffed.has(i)) continue;
      const def = BUILDINGS[next.tiles[i].building!];
      if (def.tradeCapacity || def.housing) continue; // depots trade later; habitats just house
      const recipe = recipeAt(next, i);
      const reason = missing(pool, recipe.inputs);
      if (reason) {
        stop(i, reason);
        continue;
      }
      for (const res of RESOURCE_IDS) {
        const n = recipe.inputs[res] ?? 0;
        if (n) {
          pool[res]! -= n;
          add(report.consumed, res, n);
        }
        add(pool, res, recipe.outputs[res] ?? 0);
        add(report.produced, res, recipe.outputs[res] ?? 0);
      }
      report.pollution += recipe.pollution;
      status[i] = { running: true };
    }
  }

  // 3. Colonists eat from whichever networks have food, fullest first.
  const foodNeeded = Math.ceil(next.population * COLONISTS.foodPerColonist);
  let foodEaten = 0;
  for (const pool of [...pools].sort((a, b) => (b.food ?? 0) - (a.food ?? 0))) {
    const take = Math.min(pool.food ?? 0, foodNeeded - foodEaten);
    if (take > 0) {
      pool.food! -= take;
      foodEaten += take;
    }
  }
  add(report.consumed, 'food', foodEaten);

  // 4. Trade depots follow the market orders, using this season's prices.
  const sold: Stock = {};
  const bought: Stock = {};
  networks.forEach(({ buildings }, k) => {
    const pool = pools[k];
    for (const i of buildings) {
      const def = BUILDINGS[next.tiles[i].building!];
      if (!def.tradeCapacity || !staffed.has(i)) continue;
      const recipe = recipeAt(next, i);
      const reason = missing(pool, recipe.inputs);
      if (reason) {
        stop(i, reason);
        continue;
      }
      for (const res of RESOURCE_IDS) if (recipe.inputs[res]) pool[res]! -= recipe.inputs[res]!;
      let capacity = recipe.tradeCapacity;
      for (const r of TRADE_IDS) {
        const order = next.market.orders[r];
        if (!order || order.mode === 'hold' || capacity <= 0) continue;
        const price = tradePrice(next.market, r);
        if (order.mode === 'sell') {
          const n = Math.min(capacity, (pool[r] ?? 0) - order.amount);
          if (n > 0) {
            pool[r]! -= n;
            add(sold, r, n);
            next.credits += n * price;
            capacity -= n;
          }
        } else {
          const n = Math.min(capacity, order.amount - (pool[r] ?? 0), Math.floor(next.credits / price));
          if (n > 0) {
            add(pool, r, n);
            add(bought, r, n);
            next.credits -= n * price;
            capacity -= n;
          }
        }
      }
      report.pollution += recipe.pollution;
      status[i] =
        capacity === recipe.tradeCapacity ? { running: true, note: 'nothing to trade this season' } : { running: true };
    }
  });
  for (const r of TRADE_IDS) {
    const price = tradePrice(next.market, r);
    if (sold[r]) report.trades.push({ resource: r, amount: sold[r]!, price } satisfies Trade);
    if (bought[r]) report.trades.push({ resource: r, amount: -bought[r]!, price });
  }

  // 5. Keep what's left on each network's first building, up to the storage cap.
  networks.forEach(({ buildings }, k) => {
    const keep: Stock = {};
    for (const res of RESOURCE_IDS) {
      const left = pools[k][res] ?? 0;
      if (left <= 0 || !RESOURCES[res].storable) continue;
      const kept = Math.min(left, CONFIG.storageCap);
      keep[res] = kept;
      add(report.wasted, res, left - kept);
    }
    next.tiles[buildings[0]].stock = keep;
  });

  // 6. Population: mood, births, departures and survivor pods.
  const pop = next.population;
  const homes = housing(next, faction.baseHousing);
  const shortfall = foodNeeded - foodEaten;
  const reasons: string[] = [];
  let target = COLONISTS.moodBase;
  if (foodNeeded > 0 && shortfall > 0) {
    const hit = Math.round((COLONISTS.moodHungry * shortfall) / foodNeeded);
    target -= hit;
    reasons.push(`hungry −${hit}`);
  } else {
    target += COLONISTS.moodFed;
    reasons.push(`well fed +${COLONISTS.moodFed}`);
  }
  if (pop > homes) {
    target -= COLONISTS.moodCrowded;
    reasons.push(`crowded −${COLONISTS.moodCrowded}`);
  }
  if (pop > 0 && (workers - employed) / pop > COLONISTS.idleShare) {
    target -= COLONISTS.moodIdle;
    reasons.push(`not enough work −${COLONISTS.moodIdle}`);
  }
  next.mood = Math.min(100, Math.max(0, Math.round(next.mood + (target - next.mood) / 2)));

  let left = 0;
  if (shortfall > 0) left += Math.ceil((shortfall / COLONISTS.foodPerColonist) * COLONISTS.starveLoss);
  if (next.mood < COLONISTS.leaveMood) left += 1;
  left = Math.min(left, pop);
  let born = 0;
  if (shortfall === 0 && next.mood >= COLONISTS.growthMood && pop > 0 && pop < homes) {
    born = Math.min(homes - pop, Math.max(1, Math.floor(pop * COLONISTS.growthRate)));
  }
  const arrived = rand() < COLONISTS.podChance ? COLONISTS.podSize : 0;
  next.population = pop - left + born + arrived;
  report.colonists = {
    before: pop,
    after: next.population,
    born,
    arrived,
    left,
    foodNeeded,
    foodEaten,
    workers,
    employed,
    striking,
    mood: next.mood,
    moodReasons: reasons,
  };

  // 7. Prices move with what was sold and bought.
  const before = Object.fromEntries(TRADE_IDS.map((r) => [r, tradePrice(next.market, r)]));
  updatePrices(next.market, sold, bought, rand);
  report.prices = TRADE_IDS.map((r) => {
    const price = tradePrice(next.market, r);
    return { resource: r, price, change: price - before[r] };
  });

  next.pollution += report.pollution;
  report.creditsAfter = next.credits;
  next.turn += 1;
  next.builtThisTurn = [];
  next.status = status;
  if (
    next.goalReachedTurn === null &&
    next.credits >= CONFIG.goalCredits &&
    next.turn <= CONFIG.goalSeasons
  ) {
    next.goalReachedTurn = next.turn;
    report.goalReachedThisSeason = true;
  }
  next.lastReport = report;
  return next;
}
