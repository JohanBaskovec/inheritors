import { BUILDING_LIST, BUILDINGS } from '../data/buildings';
import { COLONISTS } from '../data/colonists';
import { CONFIG } from '../data/config';
import { RESOURCES, RESOURCE_IDS, type ResourceId } from '../data/resources';
import { hiredWorkers } from './clans';
import { NetFlow } from './flow';
import { findNetworks, type Network } from './network';
import { recipeAt } from './recipe';
import { plannedBuys } from './market';
import type { BuildingStatus, GameState, Stock, Trade } from './state';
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
 * The working part of a season: buildings run in priority order, each taking
 * its crew and inputs only if it can run; colonists eat; trade depots take
 * their upkeep. Reads the state and changes nothing, so the same code runs the real
 * season and forecasts it for the interface.
 */
export function produce(state: GameState, fid: string = state.playerId): Production {
  const f = state.factions[fid];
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

  // Unhappy colonists strike, so fewer of them work. Hired Vael work too.
  const striking = f.mood < COLONISTS.strikeMood;
  const hired = fid === state.playerId ? hiredWorkers(state) : 0;
  const colonistWorkers = striking ? Math.floor(f.population * COLONISTS.strikeWorkforce) : f.population;
  const workers = colonistWorkers + hired;
  let employed = 0;
  const staffed = new Set<number>();
  const nets: NetSeason[] = findNetworks(state, fid).map((net) => ({ net, flow: new NetFlow(net, (i) => state.tiles[i].stock), made: {}, used: {} }));
  const netOf = new Map<number, NetSeason>();
  for (const ns of nets) for (const i of ns.net.buildings) netOf.set(i, ns);
  const depots: Production['depots'] = [];

  // 1. Buildings run in priority order (power and food first, trade depots
  // last). A building takes its crew and inputs only if it can run: one that
  // stops takes nothing, and what it would have used goes to the next.
  const allBuildings = state.tiles.flatMap((t, i) => (t.building && t.owner === fid ? [i] : [])).sort(byOrder);
  for (const i of allBuildings) {
    if (state.tiles[i].paused) {
      status[i] = { running: false, paused: true, reason: 'paused' };
      continue;
    }
    const def = BUILDINGS[state.tiles[i].building!];
    const recipe = recipeAt(state, i);
    if (employed + recipe.crew > workers) {
      stop(i, `needs ${recipe.crew} crew, ${workers - employed} free`);
      continue;
    }
    if (def.housing) {
      // Habitats just house.
      employed += recipe.crew;
      staffed.add(i);
      continue;
    }
    const ns = netOf.get(i)!;
    const { flow, made, used } = ns;
    const site = flow.site(i);
    const reason = (def.tradeCapacity ? null : harvestBlocked(state, i)) ?? flow.check(site, recipe.inputs);
    if (reason) {
      stop(i, reason);
      continue;
    }
    employed += recipe.crew;
    staffed.add(i);
    for (const res of RESOURCE_IDS) {
      const n = recipe.inputs[res] ?? 0;
      if (n) {
        flow.take(site, res, n);
        add(used, res, n);
        if (!def.tradeCapacity) add(consumed, res, n);
      }
      if (def.tradeCapacity) continue;
      const out = recipe.outputs[res] ?? 0;
      flow.put(site, res, out);
      add(produced, res, out);
      add(made, res, out);
    }
    pollution += recipe.pollution;
    status[i] = { running: true };
    // Depots trade later in the season, with what is left.
    if (def.tradeCapacity) depots.push({ i, flow, capacity: recipe.tradeCapacity });
  }

  // 2. Colonists eat from wherever food is, fullest store first. They walk; no freight.
  const foodNeeded = Math.ceil(f.population * COLONISTS.foodPerColonist);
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
  /** What buy orders and purchase contracts bring in at the start of the season (negative amounts). */
  bought: Trade[];
}

const cache = new WeakMap<GameState, Forecast>();

/**
 * Forecasts the season from the current state: which buildings will run,
 * which will stop and why, and what the colony will make and eat, with what
 * its buy orders and purchase contracts bring in first. Sales and events are
 * left out: they happen after production.
 * States never change once made, so each one is forecast only once.
 */
export function forecast(state: GameState): Forecast {
  const hit = cache.get(state);
  if (hit) return hit;
  // Purchases arrive before anyone works, so the season is forecast with them.
  const buys = plannedBuys(state, state.playerId);
  const p = produce(buys.state);
  const stockNow: Stock = {};
  for (const t of state.tiles) if (t.owner === state.playerId) for (const [r, n] of Object.entries(t.stock)) add(stockNow, r as ResourceId, n);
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
  const f: Forecast = { ...p, idle: Math.max(0, p.workers - p.employed), stockNow, stockAfter, net, netOf, bought: buys.trades };
  cache.set(state, f);
  return f;
}

/** Spare power and goods in a network after its buildings have run. */
export function spareIn(ns: NetSeason | undefined, r: ResourceId): number {
  if (!ns) return 0;
  return ns.flow.total(r);
}
