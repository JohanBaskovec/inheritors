import { BUILDING_LIST, BUILDINGS, type Amounts } from '../data/buildings';
import { CONFIG } from '../data/config';
import { RESOURCES, RESOURCE_IDS, type ResourceId } from '../data/resources';
import { findNetworks } from './network';
import type { BuildingStatus, GameState, SeasonReport, Stock } from './state';

const ORDER = new Map(BUILDING_LIST.map((b, i) => [b.id, i]));

function add(stock: Stock, res: ResourceId, n: number) {
  if (n) stock[res] = (stock[res] ?? 0) + n;
}

function missing(pool: Stock, inputs: Amounts): string | null {
  for (const res of RESOURCE_IDS) {
    const need = inputs[res] ?? 0;
    const have = pool[res] ?? 0;
    if (need > have) return `needs ${need} ${RESOURCES[res].name.toLowerCase()}, has ${have}`;
  }
  return null;
}

/** Runs one season and returns the new state. The input state is not changed. */
export function endTurn(state: GameState): GameState {
  const next = structuredClone(state);
  const report: SeasonReport = {
    turn: state.turn,
    creditsBefore: state.credits,
    creditsAfter: state.credits,
    finished: [...state.builtThisTurn],
    produced: {},
    consumed: {},
    sold: [],
    wasted: {},
    stopped: [],
    prices: Object.fromEntries(
      RESOURCE_IDS.filter((r) => RESOURCES[r].basePrice > 0).map((r) => [r, RESOURCES[r].basePrice]),
    ),
    goalReachedThisSeason: false,
  };
  const status: Record<number, BuildingStatus> = {};
  const sales = new Map<ResourceId, number>();

  for (const { buildings: net } of findNetworks(next)) {
    // Pool everything the network has stored.
    const pool: Stock = {};
    for (const i of net) {
      for (const res of RESOURCE_IDS) add(pool, res, next.tiles[i].stock[res] ?? 0);
      next.tiles[i].stock = {};
    }

    const ordered = [...net].sort(
      (a, b) => ORDER.get(next.tiles[a].building!)! - ORDER.get(next.tiles[b].building!)! || a - b,
    );
    for (const i of ordered) {
      const def = BUILDINGS[next.tiles[i].building!];
      const reason = missing(pool, def.inputs);
      if (reason) {
        status[i] = { running: false, reason };
        report.stopped.push({ index: i, building: def.id, reason });
        continue;
      }
      if (def.sells) {
        const { resource, max } = def.sells;
        const amount = Math.min(max, pool[resource] ?? 0);
        if (amount <= 0) {
          const r = `needs ${RESOURCES[resource].name.toLowerCase()} to sell, has 0`;
          status[i] = { running: false, reason: r };
          report.stopped.push({ index: i, building: def.id, reason: r });
          continue;
        }
        pool[resource]! -= amount;
        sales.set(resource, (sales.get(resource) ?? 0) + amount);
      }
      for (const res of RESOURCE_IDS) {
        const n = def.inputs[res] ?? 0;
        if (n) {
          pool[res]! -= n;
          add(report.consumed, res, n);
        }
        add(pool, res, def.outputs[res] ?? 0);
        add(report.produced, res, def.outputs[res] ?? 0);
      }
      status[i] = { running: true };
    }

    // Keep what's left on the network's first building, up to the storage cap.
    const keep: Stock = {};
    for (const res of RESOURCE_IDS) {
      const left = pool[res] ?? 0;
      if (left <= 0 || !RESOURCES[res].storable) continue;
      const kept = Math.min(left, CONFIG.storageCap);
      if (kept) keep[res] = kept;
      add(report.wasted, res, left - kept);
    }
    next.tiles[net[0]].stock = keep;
  }

  for (const [resource, amount] of sales) {
    const price = RESOURCES[resource].basePrice;
    report.sold.push({ resource, amount, price, earned: amount * price });
    next.credits += amount * price;
  }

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

/** Total stored goods across all networks, for the resource bar. */
export function totalStock(state: GameState): Stock {
  const total: Stock = {};
  for (const t of state.tiles) for (const res of RESOURCE_IDS) add(total, res, t.stock[res] ?? 0);
  return total;
}

/** Goods stored in the network that contains a tile. */
export function networkStock(state: GameState, net: number[]): Stock {
  const total: Stock = {};
  for (const i of net) for (const res of RESOURCE_IDS) add(total, res, state.tiles[i].stock[res] ?? 0);
  return total;
}
