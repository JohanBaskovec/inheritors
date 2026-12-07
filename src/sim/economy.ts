import { COLONISTS } from '../data/colonists';
import { CONFIG } from '../data/config';
import { CONTRACTS } from '../data/contracts';
import { FACTIONS } from '../data/factions';
import { LAW_EFFECTS } from '../data/laws';
import { RESOURCES, RESOURCE_IDS, TRADE_IDS, type ResourceId } from '../data/resources';
import { changeOpinion } from './contracts';
import { charById, houseEffects } from './family';
import { produce } from './forecast';
import { tradePrice } from './market';
import { housing } from './recipe';
import { touchedMood } from './spores';
import type { BuildingStatus, ContractResult, GameState, SeasonReport, Stock } from './state';

function add(stock: Stock, res: ResourceId, n: number) {
  if (n) stock[res] = (stock[res] ?? 0) + n;
}

/** An empty season report for a faction, before the season runs. */
export function blankReport(state: GameState, fid: string): SeasonReport {
  const f = state.factions[fid];
  return {
    turn: state.turn,
    creditsBefore: f.credits,
    creditsAfter: f.credits,
    finished: [...f.builtThisTurn],
    produced: {},
    consumed: {},
    trades: [],
    wasted: {},
    stopped: [],
    prices: [],
    colonists: {
      before: f.population,
      after: f.population,
      born: 0,
      arrived: 0,
      left: 0,
      foodNeeded: 0,
      foodEaten: 0,
      workers: 0,
      employed: 0,
      striking: false,
      mood: f.mood,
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
}

/**
 * One faction's working season, run the same way for every house: crews are
 * assigned (power and food first), each network runs its buildings,
 * colonists eat, trade depots deliver contracts (the player's) and carry out
 * market orders, leftovers are stored at each site, then the population
 * moves. Changes `next` in place, fills `report`, and adds what the faction
 * sold and bought to `sold` and `bought` for the price update.
 */
export function economySeason(
  next: GameState,
  fid: string,
  rand: () => number,
  report: SeasonReport,
  sold: Stock,
  bought: Stock,
): Record<number, BuildingStatus> {
  const f = next.factions[fid];
  const effects = houseEffects(next, fid);
  const faction = FACTIONS[f.kind];
  // 1–4. Crews, production, meals and depot upkeep: the same code the forecast runs.
  const p = produce(next, fid);
  const status = p.status;
  report.stopped = p.stopped;
  report.produced = p.produced;
  report.consumed = p.consumed;
  report.pollution = p.pollution;
  const { striking, hired, colonistWorkers, workers, employed, foodNeeded, foodEaten, depots } = p;
  const flows = p.nets.map((n) => n.flow);
  for (const t of next.tiles) if (t.owner === fid) t.stock = {};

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

  for (const c of fid === next.playerId ? next.contracts : []) {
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
      f.credits += result.credits;
    } else {
      const afford = Math.floor(f.credits / c.price);
      result.moved = shipIn(c.resource, Math.min(c.amount, afford));
      result.credits = -result.moved * c.price;
      f.credits += result.credits;
    }
    const short = c.amount - result.moved;
    if (short > 0) {
      result.penalty = Math.min(f.credits, Math.ceil(short * c.price * CONTRACTS.shortfallPenalty));
      f.credits -= result.penalty;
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
  if (fid === next.playerId) next.contracts = next.contracts.filter((c) => c.seasonsLeft > 0);

  for (const r of TRADE_IDS) {
    const order = f.orders[r];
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
        f.credits += n * price;
        report.trades.push({ resource: r, amount: n, price });
      }
    } else {
      const price = Math.max(1, Math.round(market * effects.buyFactor));
      const n = shipIn(r, Math.floor(f.credits / price), order.amount);
      if (n) {
        add(bought, r, n);
        f.credits -= n * price;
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
  const pop = f.population;
  const homes = housing(next, faction.baseHousing, fid);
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
  const fear = fid === next.playerId ? touchedMood(next) : 0;
  if (fear) {
    target -= fear;
    reasons.push(`fear of the Touched −${fear}`);
  }
  if (effects.mood) {
    target += effects.mood;
    reasons.push(`${charById(next, f.headId)?.name ?? 'The head'}'s manner ${effects.mood > 0 ? '+' : '−'}${Math.abs(effects.mood)}`);
  }
  f.mood = Math.min(100, Math.max(0, Math.round(f.mood + (target - f.mood) / 2)));

  let left = 0;
  if (shortfall > 0) left += Math.ceil((shortfall / COLONISTS.foodPerColonist) * COLONISTS.starveLoss);
  if (f.mood < COLONISTS.leaveMood) left += 1;
  left = Math.min(left, pop);
  let born = 0;
  if (shortfall === 0 && f.mood >= COLONISTS.growthMood && pop > 0 && pop < homes) {
    born = Math.min(homes - pop, Math.max(1, Math.floor(pop * COLONISTS.growthRate)));
  }
  const arrived = rand() < COLONISTS.podChance ? COLONISTS.podSize : 0;
  f.population = pop - left + born + arrived;
  report.colonists = {
    before: pop,
    after: f.population,
    born,
    arrived,
    left,
    foodNeeded,
    foodEaten,
    workers,
    employed,
    striking,
    mood: f.mood,
    moodReasons: reasons,
  };

  f.pollution += report.pollution;
  return status;
}
