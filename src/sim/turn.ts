import { BUILDING_LIST, BUILDINGS } from '../data/buildings';
import { COLONISTS } from '../data/colonists';
import { CONFIG } from '../data/config';
import { CONTRACTS } from '../data/contracts';
import { FACTIONS } from '../data/factions';
import { RESOURCES, RESOURCE_IDS, TRADE_IDS, type ResourceId } from '../data/resources';
import { changeOpinion, refreshOffers } from './contracts';
import { LAW_EFFECTS } from '../data/laws';
import { WAR } from '../data/war';
import { councilSession } from './council';
import { warSeason } from './war';
import { harvestBlocked, weaveSeason } from './weave';
import { sporeSeason, touchedMood } from './spores';
import { clanSeason, hiredWorkers } from './clans';
import { mysterySeason } from './mystery';
import { familySeason } from './dynasty';
import { rivalSeason } from './rivals';
import { rollRandomEvent } from './events';
import { head, houseEffects } from './family';
import { NetFlow } from './flow';
import { tradePrice, updatePrices } from './market';
import { findNetworks } from './network';
import { housing, recipeAt } from './recipe';
import { rngNext } from './rng';
import type { BuildingStatus, ContractResult, GameState, SeasonReport, Stock } from './state';

const ORDER = new Map(BUILDING_LIST.map((b, i) => [b.id, i]));

function add(stock: Stock, res: ResourceId, n: number) {
  if (n) stock[res] = (stock[res] ?? 0) + n;
}

/**
 * Runs one season and returns the new state; the input state is not changed.
 *
 * Order: crews are assigned (power and food first), each network runs its
 * buildings, colonists eat from any network, trade depots deliver contracts
 * and then carry out market orders, leftovers are stored at each site, then
 * the population, prices and contract offers move.
 */
export function endTurn(state: GameState): GameState {
  if (state.gameOver) return state;
  const next = structuredClone(state);
  const effects = houseEffects(next);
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
    freight: [],
    contracts: [],
    newOffers: 0,
    goalReachedThisSeason: false,
    family: [],
    politics: [],
    influence: 0,
    war: [],
    weave: [],
    clans: [],
  };
  const stop = (i: number, reason: string) => {
    status[i] = { running: false, reason };
    report.stopped.push({ index: i, building: next.tiles[i].building!, reason });
  };
  const byOrder = (a: number, b: number) =>
    ORDER.get(next.tiles[a].building!)! - ORDER.get(next.tiles[b].building!)! || a - b;

  // 1. Crews. Unhappy colonists strike, so fewer of them work.
  const striking = next.mood < COLONISTS.strikeMood;
  // Hired Vael work too, and take the jobs first.
  const hired = hiredWorkers(next);
  const colonistWorkers = striking ? Math.floor(next.population * COLONISTS.strikeWorkforce) : next.population;
  const workers = colonistWorkers + hired;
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
  const flows = networks.map((net) => new NetFlow(net, (i) => next.tiles[i].stock));
  for (const t of next.tiles) t.stock = {};
  for (const flow of flows) {
    for (const i of [...flow.net.buildings].sort(byOrder)) {
      if (!staffed.has(i)) continue;
      const def = BUILDINGS[next.tiles[i].building!];
      if (def.tradeCapacity || def.housing) continue; // depots trade later; habitats just house
      const recipe = recipeAt(next, i);
      const site = flow.site(i);
      const reason = harvestBlocked(next, i) ?? flow.check(site, recipe.inputs);
      if (reason) {
        stop(i, reason);
        continue;
      }
      for (const res of RESOURCE_IDS) {
        const n = recipe.inputs[res] ?? 0;
        if (n) {
          flow.take(site, res, n);
          add(report.consumed, res, n);
        }
        flow.put(site, res, recipe.outputs[res] ?? 0);
        add(report.produced, res, recipe.outputs[res] ?? 0);
      }
      report.pollution += recipe.pollution;
      status[i] = { running: true };
    }
  }

  // 3. Colonists eat from wherever food is, fullest store first. They walk; no freight.
  const foodNeeded = Math.ceil(next.population * COLONISTS.foodPerColonist);
  let foodEaten = 0;
  const foodPools = flows.flatMap((f) => f.pools).sort((a, b) => (b.food ?? 0) - (a.food ?? 0));
  for (const pool of foodPools) {
    const take = Math.min(pool.food ?? 0, foodNeeded - foodEaten);
    if (take > 0) {
      pool.food! -= take;
      foodEaten += take;
    }
  }
  add(report.consumed, 'food', foodEaten);

  // 4. Trade depots: crews and upkeep, then contracts, then market orders.
  const depots: { i: number; flow: NetFlow; capacity: number }[] = [];
  for (const flow of flows) {
    for (const i of flow.net.buildings) {
      const def = BUILDINGS[next.tiles[i].building!];
      if (!def.tradeCapacity || !staffed.has(i)) continue;
      const recipe = recipeAt(next, i);
      const reason = flow.check(flow.site(i), recipe.inputs);
      if (reason) {
        stop(i, reason);
        continue;
      }
      for (const res of RESOURCE_IDS) if (recipe.inputs[res]) flow.take(flow.site(i), res, recipe.inputs[res]!);
      report.pollution += recipe.pollution;
      depots.push({ i, flow, capacity: recipe.tradeCapacity });
    }
  }
  const startCapacity = new Map(depots.map((d) => [d.i, d.capacity]));

  /** Moves up to `n` units out through depots (selling); returns how many. */
  const shipOut = (r: ResourceId, n: number, keep = 0): number => {
    let moved = 0;
    for (const d of depots) {
      const site = d.flow.site(d.i);
      const k = Math.min(n - moved, d.capacity, d.flow.reachable(site, r), d.flow.total(r) - keep);
      if (k > 0) {
        d.flow.take(site, r, k);
        d.capacity -= k;
        moved += k;
      }
    }
    return moved;
  };
  /** Brings up to `n` units in through depots (buying); returns how many. */
  const shipIn = (r: ResourceId, n: number, upTo = Infinity): number => {
    let moved = 0;
    for (const d of depots) {
      const k = Math.min(n - moved, d.capacity, upTo - d.flow.total(r));
      if (k > 0) {
        d.flow.put(d.flow.site(d.i), r, k);
        d.capacity -= k;
        moved += k;
      }
    }
    return moved;
  };

  for (const c of next.contracts) {
    const result: ContractResult = {
      id: c.id,
      houseId: c.houseId,
      kind: c.kind,
      resource: c.resource,
      due: c.amount,
      moved: 0,
      credits: 0,
      penalty: 0,
      completed: false,
    };
    if (c.kind === 'supply') {
      result.moved = shipOut(c.resource, c.amount);
      result.credits = result.moved * c.price;
      next.credits += result.credits;
    } else {
      const afford = Math.floor(next.credits / c.price);
      result.moved = shipIn(c.resource, Math.min(c.amount, afford));
      result.credits = -result.moved * c.price;
      next.credits += result.credits;
    }
    const short = c.amount - result.moved;
    if (short > 0) {
      result.penalty = Math.min(next.credits, Math.ceil(short * c.price * CONTRACTS.shortfallPenalty));
      next.credits -= result.penalty;
      changeOpinion(next, c.houseId, CONTRACTS.opinionShort);
    } else {
      changeOpinion(next, c.houseId, CONTRACTS.opinionKept);
    }
    c.seasonsLeft -= 1;
    if (c.seasonsLeft <= 0) {
      result.completed = true;
      changeOpinion(next, c.houseId, CONTRACTS.opinionCompleted);
    }
    report.contracts.push(result);
  }
  next.contracts = next.contracts.filter((c) => c.seasonsLeft > 0);

  const sold: Stock = {};
  const bought: Stock = {};
  for (const r of TRADE_IDS) {
    const order = next.market.orders[r];
    if (!order || order.mode === 'hold') continue;
    const market = tradePrice(next.market, r);
    if (order.mode === 'sell') {
      // The trade tax comes off what you get.
      const price = Math.round(market * effects.sellFactor * (1 - (LAW_EFFECTS.taxRate[next.laws.tax] ?? 0)));
      // Keep the reserve in each network.
      let n = 0;
      for (const d of depots) {
        const site = d.flow.site(d.i);
        const k = Math.min(d.capacity, d.flow.reachable(site, r), d.flow.total(r) - order.amount);
        if (k > 0) {
          d.flow.take(site, r, k);
          d.capacity -= k;
          n += k;
        }
      }
      if (n) {
        add(sold, r, n);
        next.credits += n * price;
        report.trades.push({ resource: r, amount: n, price });
      }
    } else {
      const price = Math.max(1, Math.round(market * effects.buyFactor));
      const n = shipIn(r, Math.floor(next.credits / price), order.amount);
      if (n) {
        add(bought, r, n);
        next.credits -= n * price;
        report.trades.push({ resource: r, amount: -n, price });
      }
    }
  }
  for (const d of depots) {
    status[d.i] = d.capacity === startCapacity.get(d.i) ? { running: true, note: 'nothing to trade this season' } : { running: true };
  }

  // 5. Each site keeps its leftovers on its first building, up to the storage cap.
  for (const flow of flows) {
    flow.net.sites.forEach((site, k) => {
      const keep: Stock = {};
      for (const res of RESOURCE_IDS) {
        const left = flow.pools[k][res] ?? 0;
        if (left <= 0 || !RESOURCES[res].storable) continue;
        const kept = Math.min(left, CONFIG.storageCap);
        keep[res] = kept;
        add(report.wasted, res, left - kept);
      }
      next.tiles[site[0]].stock = keep;
    });
    if (flow.net.roads.length) {
      report.freight.push({ roads: flow.net.roads, used: flow.freightUsed, capacity: flow.net.capacity });
    }
  }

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
  if (pop > 0 && (colonistWorkers - Math.max(0, employed - hired)) / pop > COLONISTS.idleShare) {
    target -= COLONISTS.moodIdle;
    reasons.push(`not enough work −${COLONISTS.moodIdle}`);
  }
  const fear = touchedMood(next);
  if (fear) {
    target -= fear;
    reasons.push(`fear of the Touched −${fear}`);
  }
  if (effects.mood) {
    target += effects.mood;
    reasons.push(`${head(next)!.name}'s manner ${effects.mood > 0 ? '+' : '−'}${Math.abs(effects.mood)}`);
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

  // 7. Prices move with what was sold and bought; contracts are private deals.
  const before = Object.fromEntries(TRADE_IDS.map((r) => [r, tradePrice(next.market, r)]));
  // Wars drive up demand for alloy and parts.
  const demand = { ...bought };
  if (next.wars.length) {
    for (const r of ['alloy', 'parts'] as const) demand[r] = (demand[r] ?? 0) + Math.round(RESOURCES[r].market!.volume * WAR.warDemand);
  }
  updatePrices(next.market, sold, demand, rand);
  report.prices = TRADE_IDS.map((r) => {
    const price = tradePrice(next.market, r);
    return { resource: r, price, change: price - before[r] };
  });

  next.pollution += report.pollution;
  report.creditsAfter = next.credits;
  next.turn += 1;
  report.newOffers = refreshOffers(next, rand);
  report.family = familySeason(next, rand);
  const influenceBefore = next.influence;
  report.politics = rivalSeason(next, rand);
  councilSession(next, rand, report.politics);
  report.influence = next.influence - influenceBefore;
  if (!next.gameOver) report.war = warSeason(next, rand);
  report.weave = [...weaveSeason(next, report.pollution, rand), ...sporeSeason(next, rand)];
  report.clans = clanSeason(next);
  if (!next.gameOver) report.weave.push(...mysterySeason(next, rand));
  report.creditsAfter = next.credits;
  if (!next.gameOver) rollRandomEvent(next, rand);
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
