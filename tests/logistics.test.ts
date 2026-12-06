import { describe, expect, it } from 'vitest';
import { acceptOffer, cancelContract, cancelFee, declineOffer, refreshOffers } from '../src/sim/contracts';
import { findNetworks } from '../src/sim/network';
import { createRng } from '../src/sim/rng';
import type { GameState } from '../src/sim/state';
import { endTurn } from '../src/sim/turn';
import { migrate } from '../src/save/migrate';
import { newGame } from '../src/sim/mapgen';
import { apply, at, blankState, build, buildRoad, upgradeRoad } from './helpers';

/** Three mines with their own generator, linked by a road of `length` hexes to a smelter site. */
function longHaul(length: number): GameState {
  const rock = [at(2, 3), at(3, 3), at(2, 4)];
  let s = blankState({ rock, credits: 5000, population: 30 });
  s = apply(s, (s) => build(s, at(2, 2), 'generator'), (s) => build(s, at(3, 2), 'generator'));
  for (const r of rock) s = apply(s, (s) => build(s, r, 'mine'));
  for (let k = 0; k < length; k++) s = apply(s, (s) => buildRoad(s, at(4 + k, 3)));
  const far = 4 + length;
  s = apply(
    s,
    (s) => build(s, at(far, 3), 'smelter'),
    (s) => build(s, at(far + 1, 3), 'smelter'),
    (s) => build(s, at(far, 2), 'generator'),
    (s) => build(s, at(far + 1, 2), 'generator'),
  );
  return s;
}

describe('sites and freight', () => {
  it('splits a network into sites of touching buildings', () => {
    const net = findNetworks(longHaul(2));
    expect(net).toHaveLength(1);
    expect(net[0].sites).toHaveLength(2);
    expect(net[0].capacity).toBe(10);
  });

  it('limits goods crossing roads to the network capacity', () => {
    // Mines make 5+6+5 = 16 ore (neighbour bonuses); two smelters want 8; roads carry 10.
    let s = longHaul(2);
    s = endTurn(s); // first season: ore is made after... same season, carried by road
    const r = s.lastReport!;
    expect(r.freight[0]).toMatchObject({ used: 8, capacity: 10 });
    expect(r.produced.alloy).toBe(4);
  });

  it('stops a building when roads are full', () => {
    let s = longHaul(2);
    s = apply(s, (s) => build(s, at(8, 3), 'smelter'), (s) => build(s, at(8, 2), 'generator'));
    const next = endTurn(s);
    const reasons = next.lastReport!.stopped.map((x) => x.reason);
    expect(reasons).toContain('needs 4 ore, roads full (0 on site)');
    expect(next.lastReport!.freight[0].used).toBe(8);
  });

  it('rail carries more', () => {
    let s = longHaul(2);
    s = apply(s, (s) => build(s, at(8, 3), 'smelter'), (s) => build(s, at(8, 2), 'generator'));
    s = apply(s, (s) => upgradeRoad(s, at(4, 3)), (s) => upgradeRoad(s, at(5, 3)));
    expect(findNetworks(s)[0].capacity).toBe(30);
    const next = endTurn(s);
    expect(next.lastReport!.freight[0]).toMatchObject({ used: 12, capacity: 30 });
    expect(next.lastReport!.produced.alloy).toBe(6);
  });

  it('the weakest road sets the capacity', () => {
    const s = apply(longHaul(2), (s) => upgradeRoad(s, at(4, 3)));
    expect(findNetworks(s)[0].capacity).toBe(10);
  });

  it('keeps leftovers at each site', () => {
    const s = endTurn(longHaul(2));
    expect(s.tiles[at(2, 2)].stock.ore).toBe(8); // 16 made, 8 hauled away
  });
});

describe('contracts', () => {
  function withDepot(): GameState {
    const s = apply(blankState({ credits: 1000 }), (s) => build(s, at(2, 2), 'depot'));
    s.market.orders.alloy = { mode: 'hold', amount: 0 };
    return s;
  }

  it('offers appear after the first seasons and expire', () => {
    const s = newGame(1);
    s.turn = 5;
    const rand = createRng(7);
    let added = 0;
    for (let k = 0; k < 30 && !added; k++) added = refreshOffers(s, rand);
    expect(s.offers).toHaveLength(1);
    const o = s.offers[0];
    expect(o.price).toBeGreaterThan(0);
    s.turn = o.expiresTurn;
    s.offers = s.offers.filter((x) => x.expiresTurn > s.turn);
    expect(s.offers).toHaveLength(0);
  });

  it('delivers a supply contract through depots and pays the fixed price', () => {
    let s = withDepot();
    s.offers = [{ id: 1, houseId: 'okafor', kind: 'supply', resource: 'alloy', amount: 4, price: 50, seasons: 2, seasonsLeft: 2, expiresTurn: 9 }];
    s = apply(s, (s) => acceptOffer(s, 1));
    s.tiles[at(2, 2)].stock = { alloy: 10 };
    s = endTurn(s);
    expect(s.lastReport!.contracts[0]).toMatchObject({ moved: 4, credits: 200, penalty: 0, completed: false });
    expect(s.credits).toBe(1000 - 60 + 200);
    expect(s.houses.okafor.opinion).toBe(1);
    s = endTurn(s);
    expect(s.lastReport!.contracts[0]).toMatchObject({ moved: 4, completed: true });
    expect(s.contracts).toHaveLength(0);
    expect(s.houses.okafor.opinion).toBe(7);
  });

  it('charges a penalty and costs goodwill when short', () => {
    let s = withDepot();
    s.contracts = [{ id: 1, houseId: 'sato', kind: 'supply', resource: 'alloy', amount: 4, price: 50, seasons: 8, seasonsLeft: 8 }];
    s.tiles[at(2, 2)].stock = { alloy: 1 };
    s = endTurn(s);
    expect(s.lastReport!.contracts[0]).toMatchObject({ moved: 1, credits: 50, penalty: 75 });
    expect(s.houses.sato.opinion).toBe(-5);
  });

  it('receives a purchase contract and pays for it', () => {
    let s = withDepot();
    s.contracts = [{ id: 1, houseId: 'demir', kind: 'purchase', resource: 'food', amount: 6, price: 9, seasons: 8, seasonsLeft: 8 }];
    s.population = 1; // crews the depot; eats 1 food
    s = endTurn(s);
    expect(s.lastReport!.contracts[0]).toMatchObject({ moved: 6, credits: -54 });
    expect(s.tiles[at(2, 2)].stock.food).toBe(6);
    expect(s.lastReport!.colonists.foodEaten).toBe(0); // colonists eat before deliveries arrive
  });

  it('contracts go before market orders and share depot capacity', () => {
    let s = withDepot();
    s.contracts = [{ id: 1, houseId: 'okafor', kind: 'supply', resource: 'alloy', amount: 8, price: 50, seasons: 8, seasonsLeft: 8 }];
    s.market.orders.alloy = { mode: 'sell', amount: 0 };
    s.tiles[at(2, 2)].stock = { alloy: 30 };
    s = endTurn(s);
    expect(s.lastReport!.contracts[0].moved).toBe(8);
    expect(s.lastReport!.trades).toEqual([{ resource: 'alloy', amount: 2, price: 40 }]);
  });

  it('cancelling costs two seasons of value and goodwill; declining is free', () => {
    let s = withDepot();
    s.contracts = [{ id: 1, houseId: 'okafor', kind: 'supply', resource: 'alloy', amount: 4, price: 50, seasons: 8, seasonsLeft: 8 }];
    expect(cancelFee(s.contracts[0])).toBe(400);
    s = apply(s, (s) => cancelContract(s, 1));
    expect(s.credits).toBe(1000 - 60 - 400);
    expect(s.houses.okafor.opinion).toBe(-15);
    s.offers = [{ id: 2, houseId: 'sato', kind: 'supply', resource: 'ore', amount: 4, price: 9, seasons: 8, seasonsLeft: 8, expiresTurn: 5 }];
    s = apply(s, (s) => declineOffer(s, 2));
    expect(s.offers).toHaveLength(0);
    expect(s.houses.sato.opinion).toBe(0);
  });
});

describe('save migration to version 3', () => {
  it('turns road flags into road kinds', () => {
    const v2 = structuredClone(newGame(5)) as unknown as Record<string, unknown>;
    v2.version = 2;
    for (const k of ['houses', 'contracts', 'offers', 'nextContractId']) delete v2[k];
    const tiles = v2.tiles as Record<string, unknown>[];
    tiles.forEach((t, i) => (t.road = i === 3));
    const m = migrate(v2)!;
    expect(m.version).toBe(13);
    expect(m.tiles[3].road).toBe('road');
    expect(m.tiles[4].road).toBeNull();
    expect(m.houses.okafor.opinion).toBe(0);
    expect(() => endTurn(m)).not.toThrow();
  });
});
