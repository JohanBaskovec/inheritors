import { COLONISTS } from '../data/colonists';
import { CONFIG } from '../data/config';
import { CONTRACTS } from '../data/contracts';
import { FACTIONS } from '../data/factions';
import { RESOURCES, RESOURCE_IDS, type ResourceId } from '../data/resources';
import { changeOpinion } from './contracts';
import { charById, houseEffects } from './family';
import { produce, type Production } from './forecast';
import { buyingDesk, marketBuys, marketSells, receive, sellingDesk, settlePrices, ship, tradesOf, type Desk } from './market';
import { recipeAt } from './recipe';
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

/** One house's season so far: what its buildings did, and its depots for selling. */
export interface Work {
  fid: string;
  p: Production;
  status: Record<number, BuildingStatus>;
  /** Each depot's room at the start of the season, to tell the idle ones. */
  startCapacity: Map<number, number>;
  desk: Desk;
}

/**
 * The player's contracts of one kind through its depots: purchases arrive
 * at the start of the season with the market's buying, deliveries go out
 * before the market's selling.
 */
export function deliverContracts(next: GameState, kind: 'supply' | 'purchase', desk: Desk, report: SeasonReport) {
  const f = next.factions[desk.fid];
  for (const c of next.contracts) {
    if (c.kind !== kind) continue;
    const result: ContractResult = { id: c.id, houseId: c.houseId, kind: c.kind, resource: c.resource, due: c.amount, moved: 0, credits: 0, penalty: 0, completed: false };
    if (kind === 'supply') {
      result.moved = ship(desk, c.resource, c.amount);
      result.credits = result.moved * c.price;
    } else {
      result.moved = receive(next, desk, c.resource, Math.min(c.amount, Math.floor(f.credits / c.price)));
      result.credits = -result.moved * c.price;
    }
    f.credits += result.credits;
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
}

/**
 * One house's working season, after the market's buying: crews are
 * assigned (power and food first), each network runs its buildings and
 * colonists eat. The goods move into each network's flow for selling.
 */
export function workSeason(next: GameState, fid: string, report: SeasonReport, bought: Desk): Work {
  // 1–4. Crews, production, meals and depot upkeep: the same code the forecast runs.
  const p = produce(next, fid);
  report.stopped = p.stopped;
  report.produced = p.produced;
  report.consumed = p.consumed;
  report.pollution = p.pollution;
  for (const t of next.tiles) if (t.owner === fid) t.stock = {};
  // What the depots already moved this season, buying, they can't move again.
  const used = new Map(bought.docks.map((d) => [d.i, recipeAt(next, d.i).tradeCapacity - d.capacity]));
  const docks = p.depots.map((d) => ({ i: d.i, flow: d.flow, capacity: Math.max(0, d.capacity - (used.get(d.i) ?? 0)) }));
  const startCapacity = new Map(p.depots.map((d) => [d.i, d.capacity]));
  return { fid, p, status: p.status, startCapacity, desk: sellingDesk(fid, docks, p.nets.map((n) => n.flow)) };
}

/**
 * The rest of a house's season, after the market's selling: leftovers are
 * stored at each site, then the population moves. Fills `report`.
 */
export function finishSeason(next: GameState, work: Work, rand: () => number, report: SeasonReport): Record<number, BuildingStatus> {
  const { fid, p, status, startCapacity } = work;
  const f = next.factions[fid];
  const effects = houseEffects(next, fid);
  const faction = FACTIONS[f.kind];
  const { striking, hired, colonistWorkers, workers, employed, foodNeeded, foodEaten } = p;
  const flows = p.nets.map((n) => n.flow);
  for (const d of work.desk.docks) {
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

/**
 * Every house's season on the one market, in this order: the player's
 * purchase contracts arrive and buy orders are filled (the houses taking
 * turns, a unit at a time), every house works, the player's supply contracts
 * go out and sell orders are filled, then each house stores its leftovers
 * and its population moves. Last, prices drift toward the balance set by
 * what the houses made and used, plus `wanted` (goods wanted elsewhere, such
 * as by wars). The player, if among `fids`, should come first.
 */
export function houseSeasons(
  next: GameState,
  fids: string[],
  rand: () => number,
  reports: Record<string, SeasonReport>,
  wanted: Stock = {},
): Record<string, Record<number, BuildingStatus>> {
  const buying = fids.map((fid) => buyingDesk(next, fid));
  buying.forEach((desk) => {
    if (desk.fid === next.playerId) deliverContracts(next, 'purchase', desk, reports[desk.fid]);
  });
  marketBuys(next, buying);
  const works = fids.map((fid, k) => workSeason(next, fid, reports[fid], buying[k]));
  for (const w of works) if (w.fid === next.playerId) deliverContracts(next, 'supply', w.desk, reports[w.fid]);
  next.contracts = next.contracts.filter((c) => c.seasonsLeft > 0);
  marketSells(next, works.map((w) => w.desk));
  const statuses: Record<string, Record<number, BuildingStatus>> = {};
  const made: Stock = {};
  const used: Stock = { ...wanted };
  works.forEach((w, k) => {
    reports[w.fid].trades = [...tradesOf(buying[k]), ...tradesOf(w.desk)];
    statuses[w.fid] = finishSeason(next, w, rand, reports[w.fid]);
    for (const [r, n] of Object.entries(w.p.produced)) add(made, r as ResourceId, n);
    for (const [r, n] of Object.entries(w.p.consumed)) add(used, r as ResourceId, n);
  });
  settlePrices(next.market, made, used);
  return statuses;
}
