import { BUILDING_LIST, BUILDINGS } from '../data/buildings';
import { COLONISTS } from '../data/colonists';
import { CONFIG } from '../data/config';
import { RESOURCES, RESOURCE_IDS, type ResourceId } from '../data/resources';
import { hiredWorkers } from './clans';
import { NetFlow } from './flow';
import { findNetworks, type Network } from './network';
import { recipeAt } from './recipe';
import type { BuildingStatus, GameState, Stock } from './state';
import { harvestBlocked } from './weave';

const ORDER = new Map(BUILDING_LIST.map((b, i) => [b.id, i]));

function add(stock: Stock, res: ResourceId, n: number) {
  if (n) stock[res] = (stock[res] ?? 0) + n;
}

/** One network's season: what it made and used, and its goods afterwards. */
export interface NetSeason {
  net: Network;
  flow: NetFlow;
  made: Stock;
  used: Stock;
}

export interface Production {
  status: Record<number, BuildingStatus>;
  stopped: { index: number; building: NonNullable<GameState['tiles'][number]['building']>; reason: string }[];
  staffed: Set<number>;
  /** Everyone who can work: colonists (fewer when striking) and hired Vael. */
  workers: number;
  colonistWorkers: number;
  hired: number;
  employed: number;
  striking: boolean;
  produced: Stock;
  consumed: Stock;
  pollution: number;
  foodNeeded: number;
  foodEaten: number;
  nets: NetSeason[];
  /** Working trade depots and how many goods each can move. */
  depots: { i: number; flow: NetFlow; capacity: number }[];
}

/**
 * The working part of a season: crews are assigned (power and food first),
 * each network runs its buildings, colonists eat, and trade depots take their
 * upkeep. Reads the state and changes nothing, so the same code runs the real
 * season and forecasts it for the interface.
 */
export function produce(state: GameState): Production {
  const status: Record<number, BuildingStatus> = {};
  const stopped: Production['stopped'] = [];
  const produced: Stock = {};
  const consumed: Stock = {};
  let pollution = 0;
  const stop = (i: number, reason: string) => {
    status[i] = { running: false, reason };
    stopped.push({ index: i, building: state.tiles[i].building!, reason });
  };
  const byOrder = (a: number, b: number) => ORDER.get(state.tiles[a].building!)! - ORDER.get(state.tiles[b].building!)! || a - b;

  // 1. Crews. Unhappy colonists strike, so fewer of them work.
  const striking = state.mood < COLONISTS.strikeMood;
  // Hired Vael work too, and take the jobs first.
  const hired = hiredWorkers(state);
  const colonistWorkers = striking ? Math.floor(state.population * COLONISTS.strikeWorkforce) : state.population;
  const workers = colonistWorkers + hired;
  let employed = 0;
  const staffed = new Set<number>();
  const allBuildings = state.tiles.flatMap((t, i) => (t.building ? [i] : [])).sort(byOrder);
  for (const i of allBuildings) {
    if (state.tiles[i].paused) {
      status[i] = { running: false, paused: true, reason: 'paused' };
      continue;
    }
    const crew = recipeAt(state, i).crew;
    if (employed + crew <= workers) {
      employed += crew;
      staffed.add(i);
    } else if (crew > 0) {
      stop(i, `needs ${crew} crew, ${workers - employed} free`);
    }
  }

  // 2. Production, network by network.
  const nets: NetSeason[] = findNetworks(state).map((net) => ({ net, flow: new NetFlow(net, (i) => state.tiles[i].stock), made: {}, used: {} }));
  for (const { net, flow, made, used } of nets) {
    for (const i of [...net.buildings].sort(byOrder)) {
      if (!staffed.has(i)) continue;
      const def = BUILDINGS[state.tiles[i].building!];
      if (def.tradeCapacity || def.housing) continue; // depots trade later; habitats just house
      const recipe = recipeAt(state, i);
      const site = flow.site(i);
      const reason = harvestBlocked(state, i) ?? flow.check(site, recipe.inputs);
      if (reason) {
        stop(i, reason);
        continue;
      }
      for (const res of RESOURCE_IDS) {
        const n = recipe.inputs[res] ?? 0;
        if (n) {
          flow.take(site, res, n);
          add(consumed, res, n);
          add(used, res, n);
        }
        const out = recipe.outputs[res] ?? 0;
        flow.put(site, res, out);
        add(produced, res, out);
        add(made, res, out);
      }
      pollution += recipe.pollution;
      status[i] = { running: true };
    }
  }

  // 3. Colonists eat from wherever food is, fullest store first. They walk; no freight.
  const foodNeeded = Math.ceil(state.population * COLONISTS.foodPerColonist);
  let foodEaten = 0;
  const foodPools = nets.flatMap((n) => n.flow.pools).sort((a, b) => (b.food ?? 0) - (a.food ?? 0));
  for (const pool of foodPools) {
    const take = Math.min(pool.food ?? 0, foodNeeded - foodEaten);
    if (take > 0) {
      pool.food! -= take;
      foodEaten += take;
    }
  }
  add(consumed, 'food', foodEaten);

  // 4. Trade depots: crews and upkeep. Trading itself happens in the season.
  const depots: Production['depots'] = [];
  for (const { net, flow, used } of nets) {
    for (const i of net.buildings) {
      const def = BUILDINGS[state.tiles[i].building!];
      if (!def.tradeCapacity || !staffed.has(i)) continue;
      const recipe = recipeAt(state, i);
      const reason = flow.check(flow.site(i), recipe.inputs);
      if (reason) {
        stop(i, reason);
        continue;
      }
      for (const res of RESOURCE_IDS) {
        const n = recipe.inputs[res] ?? 0;
        if (n) {
          flow.take(flow.site(i), res, n);
          add(used, res, n);
        }
      }
      pollution += recipe.pollution;
      depots.push({ i, flow, capacity: recipe.tradeCapacity });
      status[i] = { running: true };
    }
  }

  return { status, stopped, staffed, workers, colonistWorkers, hired, employed, striking, produced, consumed, pollution, foodNeeded, foodEaten, nets, depots };
}

/** What the coming season looks like if the turn ended now. */
export interface Forecast extends Production {
  /** Workers with no job. */
  idle: number;
  /** Stored goods now, and after the season (before trade, after storage limits). */
  stockNow: Stock;
  stockAfter: Stock;
  /** Change in stored goods over the season, before trade. */
  net: Stock;
  /** Building tile → its network's season. */
  netOf: Map<number, NetSeason>;
}

const cache = new WeakMap<GameState, Forecast>();

/**
 * Forecasts the season from the current state: which buildings will run,
 * which will stop and why, and what the colony will make and eat. Market
 * orders, contracts and events are left out: they happen after production.
 * States never change once made, so each one is forecast only once.
 */
export function forecast(state: GameState): Forecast {
  const hit = cache.get(state);
  if (hit) return hit;
  const p = produce(state);
  const stockNow: Stock = {};
  for (const t of state.tiles) for (const [r, n] of Object.entries(t.stock)) add(stockNow, r as ResourceId, n);
  const stockAfter: Stock = {};
  const netOf = new Map<number, NetSeason>();
  for (const ns of p.nets) {
    for (const i of ns.net.buildings) netOf.set(i, ns);
    for (const pool of ns.flow.pools) {
      for (const r of RESOURCE_IDS) {
        if (!RESOURCES[r].storable) continue;
        add(stockAfter, r, Math.min(pool[r] ?? 0, CONFIG.storageCap));
      }
    }
  }
  const net: Stock = {};
  for (const r of RESOURCE_IDS) {
    if (!RESOURCES[r].storable) continue;
    add(net, r, (stockAfter[r] ?? 0) - (stockNow[r] ?? 0));
  }
  const f: Forecast = { ...p, idle: Math.max(0, p.workers - p.employed), stockNow, stockAfter, net, netOf };
  cache.set(state, f);
  return f;
}

/** Spare power and goods in a network after its buildings have run. */
export function spareIn(ns: NetSeason | undefined, r: ResourceId): number {
  if (!ns) return 0;
  return ns.flow.total(r);
}
