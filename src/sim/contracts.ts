import { agendaOf } from './temper';
import type { HouseDef } from '../data/houses';
import { houseDefs } from './houses';
import { player } from './factions';
import { houseEffects } from './family';
import { CONTRACTS } from '../data/contracts';

import type { ResourceId } from '../data/resources';
import type { ActionResult } from './actions';
import { tradePrice } from './market';
import type { Contract, GameState } from './state';

function pick<T>(items: T[], rand: () => number): T {
  return items[Math.floor(rand() * items.length) % items.length];
}

function between([lo, hi]: number[], rand: () => number): number {
  return lo + (hi - lo) * rand();
}

/** Drops expired offers and sometimes adds a new one. Returns how many were added. */
export function refreshOffers(state: GameState, rand: () => number): number {
  state.offers = state.offers.filter((o) => o.expiresTurn > state.turn);
  if (state.turn < CONTRACTS.firstOfferTurn || state.offers.length >= CONTRACTS.maxOffers) return 0;
  if (rand() >= CONTRACTS.offerChance + houseEffects(state).offerBonus) return 0;
  const house = pick(houseDefs(state), rand);
  // Favour the house's first wants.
  const wants = agendaOf(state, house.id).wants;
  const resource = wants[Math.min(Math.floor(rand() * rand() * wants.length), wants.length - 1)] as ResourceId;
  const kind: Contract['kind'] = rand() < CONTRACTS.supplyShare ? 'supply' : 'purchase';
  const amount = Math.round(between(CONTRACTS.amounts[resource], rand));
  const seasons = pick(CONTRACTS.durations, rand);
  const factor = between(kind === 'supply' ? CONTRACTS.supplyPrice : CONTRACTS.purchasePrice, rand);
  const price = Math.max(1, Math.round(tradePrice(state.market, resource) * factor));
  state.offers.push({
    id: state.nextContractId++,
    houseId: house.id,
    kind,
    resource,
    amount,
    price,
    seasons,
    seasonsLeft: seasons,
    expiresTurn: state.turn + CONTRACTS.offerSeasons,
  });
  return 1;
}

export function acceptOffer(state: GameState, id: number): ActionResult {
  const offer = state.offers.find((o) => o.id === id);
  if (!offer) return { ok: false, error: 'That offer is no longer open' };
  const next = structuredClone(state);
  next.offers = next.offers.filter((o) => o.id !== id);
  const { expiresTurn: _, ...contract } = offer;
  next.contracts.push(contract);
  return { ok: true, state: next };
}

export function declineOffer(state: GameState, id: number): ActionResult {
  const next = structuredClone(state);
  next.offers = next.offers.filter((o) => o.id !== id);
  return { ok: true, state: next };
}

export function cancelFee(c: Contract): number {
  return c.amount * c.price * CONTRACTS.cancelSeasons;
}

export function cancelContract(state: GameState, id: number): ActionResult {
  const c = state.contracts.find((x) => x.id === id);
  if (!c) return { ok: false, error: 'No such contract' };
  const fee = cancelFee(c);
  if (player(state).credits < fee) return { ok: false, error: `Cancelling costs ${fee} credits, you have ${player(state).credits}` };
  const next = structuredClone(state);
  player(next).credits -= fee;
  next.contracts = next.contracts.filter((x) => x.id !== id);
  changeOpinion(next, c.houseId, CONTRACTS.opinionCancelled);
  return { ok: true, state: next };
}

export function changeOpinion(state: GameState, houseId: string, delta: number) {
  const h = (state.houses[houseId] ??= { opinion: 0 });
  h.opinion = Math.max(-100, Math.min(100, h.opinion + delta));
}

export function newHouses(defs: HouseDef[]): GameState['houses'] {
  return Object.fromEntries(defs.map((h) => [h.id, { opinion: 0 }]));
}
