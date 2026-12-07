import { SAVE_VERSION } from '../src/sim/state';
import { player } from '../src/sim/factions';
import { describe, expect, it } from 'vitest';
import { canUpgrade } from '../src/sim/actions';
import { newGame } from '../src/sim/mapgen';
import { recipeAt } from '../src/sim/recipe';
import { endTurn } from '../src/sim/turn';
import { migrate } from '../src/save/migrate';
import { apply, at, blankState, build, setOrder, upgrade } from './helpers';
import { balancePrice, newMarket, settlePrices } from '../src/sim/market';
import { forecast } from '../src/sim/forecast';
import { newFaction } from '../src/sim/factions';
import { blankReport, houseSeasons } from '../src/sim/economy';
import type { GameState } from '../src/sim/state';

/** Just the houses' season on the market, without the planner or the rest of the turn. */
function houseSeasonsOnly(state: GameState): GameState {
  const s = structuredClone(state);
  const fids = Object.keys(s.factions);
  const reports = Object.fromEntries(fids.map((f) => [f, blankReport(s, f)]));
  houseSeasons(s, fids, () => 0.5, reports);
  for (const f of fids) s.factions[f].lastReport = reports[f];
  return s;
}

describe('crews', () => {
  it('staffs power first and stops what it cannot staff', () => {
    const mine = at(5, 5);
    const s = apply(
      blankState({ rock: [mine], population: 3 }),
      (s) => build(s, at(4, 5), 'generator'),
      (s) => build(s, mine, 'mine'),
      (s) => build(s, at(6, 5), 'smelter'),
    );
    const next = endTurn(s);
    expect(player(next).status[mine]).toEqual({ running: true });
    expect(player(next).status[at(6, 5)]).toEqual({ running: false, reason: 'needs 2 crew, 0 free' });
    expect(player(next).lastReport!.colonists.employed).toBe(3);
  });

  it('habitats need no crew', () => {
    const s = apply(blankState({ population: 0 }), (s) => build(s, at(2, 2), 'habitat'));
    expect(player(endTurn(s)).lastReport!.stopped).toEqual([]);
  });
});

describe('automation tiers', () => {
  function mineSite() {
    const mine = at(5, 5);
    const s = apply(
      blankState({ rock: [mine] }),
      (s) => build(s, at(4, 5), 'generator'),
      (s) => build(s, at(4, 6), 'generator'),
      (s) => build(s, mine, 'mine'),
    );
    return { s, mine };
  }

  it('needs machine parts in the network to upgrade', () => {
    const { s, mine } = mineSite();
    expect(canUpgrade(s, mine)).toBe('Needs 2 machine parts in this network, has 0');
    s.tiles[at(4, 5)].stock = { parts: 2 };
    const up = apply(s, (s) => upgrade(s, mine));
    expect(up.tiles[mine].tier).toBe('mechanized');
    expect(up.tiles[at(4, 5)].stock.parts).toBe(0);
    expect(player(up).credits).toBe(player(s).credits - 25);
  });

  it('mechanized halves crew, adds power and output', () => {
    const { s, mine } = mineSite();
    s.tiles[mine].tier = 'mechanized';
    expect(recipeAt(s, mine)).toMatchObject({ crew: 1, inputs: { power: 3 }, outputs: { ore: 6 }, pollution: 1 });
    expect(player(endTurn(s)).lastReport!.produced.ore).toBe(6);
  });

  it('automated needs no crew but uses a machine part each season', () => {
    const { s, mine } = mineSite();
    s.tiles[mine].tier = 'automated';
    expect(recipeAt(s, mine)).toMatchObject({ crew: 0, inputs: { power: 4, parts: 1 }, outputs: { ore: 8 } });
    expect(player(endTurn(s)).status[mine]).toEqual({ running: false, reason: 'needs 1 machine parts, has 0' });
    s.tiles[at(4, 5)].stock = { parts: 1 };
    const next = endTurn(s);
    expect(player(next).status[mine]).toEqual({ running: true });
    expect(player(next).pollution).toBe(3);
  });
});

describe('neighbour bonuses', () => {
  it('mines next to mines dig more, up to the cap', () => {
    const rock = [at(5, 5), at(6, 5), at(7, 5), at(6, 4)];
    let s = blankState({ rock });
    for (const r of rock) s = apply(s, (s) => build(s, r, 'mine'));
    expect(recipeAt(s, at(6, 5)).outputs.ore).toBe(6); // three neighbours, capped at +2
    expect(recipeAt(s, at(7, 5)).outputs.ore).toBe(5); // one neighbour
  });

  it('hydroponics next to a purifier grows more food', () => {
    const s = apply(
      blankState({ ice: [at(5, 5)] }),
      (s) => build(s, at(5, 5), 'purifier'),
      (s) => build(s, at(6, 5), 'hydroponics'),
    );
    expect(recipeAt(s, at(6, 5))).toMatchObject({ outputs: { food: 5 }, bonus: { food: 1 } });
  });
});

describe('colonists', () => {
  it('eat food, and grow when fed and housed', () => {
    const s = apply(blankState({ population: 8 }), (s) => build(s, at(2, 2), 'habitat'));
    s.tiles[at(2, 2)].stock = { food: 20 };
    const next = endTurn(s);
    expect(player(next).lastReport!.colonists).toMatchObject({ foodNeeded: 4, foodEaten: 4, born: 1 });
    expect(next.tiles[at(2, 2)].stock.food).toBe(16);
    expect(player(next).population).toBe(9);
  });

  it('leave and lose mood when hungry', () => {
    const s = apply(blankState({ population: 8 }), (s) => build(s, at(2, 2), 'habitat'));
    const next = endTurn(s);
    expect(player(next).lastReport!.colonists.left).toBe(2);
    expect(player(next).population).toBe(6);
    expect(player(next).mood).toBeLessThan(60);
  });

  it('strike when mood is low', () => {
    const s = apply(blankState({ population: 8 }), (s) => build(s, at(2, 2), 'generator'));
    player(s).mood = 30;
    expect(player(endTurn(s)).lastReport!.colonists).toMatchObject({ striking: true, workers: 6 });
  });
});

describe('market', () => {
  it('selling lowers the price, buying raises it, a unit at a time', () => {
    const base = apply(blankState(), (s) => build(s, at(2, 2), 'depot'));
    const quiet = endTurn(base);

    const s = apply(base, (s) => setOrder(s, 'alloy', { sell: { limit: 1, perSeason: 0, stock: 0 } }));
    s.tiles[at(2, 2)].stock = { alloy: 10 };
    const sold = endTurn(s);
    const sale = player(sold).lastReport!.trades.find((t) => t.resource === 'alloy')!;
    expect(sale.amount).toBe(10);
    // The first unit sells at 40; each one after a little lower.
    expect(sale.price).toBeLessThan(40);
    expect(sale.price).toBeGreaterThan(35);
    expect(sold.market.prices.alloy!).toBeLessThan(quiet.market.prices.alloy! - 1);

    const b = apply(base, (s) => setOrder(s, 'food', { buy: { limit: 999, perSeason: 0, stock: 8 } }));
    const bought = endTurn(b);
    const buy = player(bought).lastReport!.trades.find((t) => t.resource === 'food')!;
    expect(buy.amount).toBe(-8);
    expect(buy.price).toBeGreaterThanOrEqual(12);
    expect(bought.market.prices.food!).toBeGreaterThan(quiet.market.prices.food! + 0.5);
  });

  it('a sell order stops at its price floor and its limit per season', () => {
    const base = apply(blankState(), (s) => build(s, at(2, 2), 'depot'));
    base.tiles[at(2, 2)].stock = { alloy: 20 };
    const floor = endTurn(apply(base, (s) => setOrder(s, 'alloy', { sell: { limit: 39, perSeason: 0, stock: 0 } })));
    const sold = player(floor).lastReport!.trades.find((t) => t.resource === 'alloy')!.amount;
    expect(sold).toBeGreaterThan(0);
    expect(sold).toBeLessThan(10);
    const capped = endTurn(apply(base, (s) => setOrder(s, 'alloy', { sell: { limit: 1, perSeason: 3, stock: 0 } })));
    expect(player(capped).lastReport!.trades).toContainEqual(expect.objectContaining({ resource: 'alloy', amount: 3 }));
    const priced = endTurn(apply(base, (s) => setOrder(s, 'alloy', { sell: { limit: 41, perSeason: 0, stock: 0 } })));
    expect(player(priced).lastReport!.trades.find((t) => t.resource === 'alloy')).toBeUndefined();
  });

  it('a buy order stops at its price ceiling and its store ceiling', () => {
    const base = apply(blankState(), (s) => build(s, at(2, 2), 'depot'));
    base.tiles[at(2, 2)].stock = { food: 5 };
    const topped = endTurn(apply(base, (s) => setOrder(s, 'food', { buy: { limit: 999, perSeason: 0, stock: 9 } })));
    expect(player(topped).lastReport!.trades).toContainEqual(expect.objectContaining({ resource: 'food', amount: -4 }));
    const dear = endTurn(apply(base, (s) => setOrder(s, 'food', { buy: { limit: 11, perSeason: 0, stock: 50 } })));
    expect(player(dear).lastReport!.trades.find((t) => t.resource === 'food')).toBeUndefined();
  });

  it('a good can have a buy and a sell order at once, selling dearer than it buys', () => {
    const s = apply(blankState(), (s) => setOrder(s, 'ore', { buy: { limit: 9, perSeason: 0, stock: 10 }, sell: { limit: 5, perSeason: 0, stock: 20 } }));
    expect(player(s).orders.ore).toEqual({ buy: { limit: 9, perSeason: 0, stock: 10 }, sell: { limit: 10, perSeason: 0, stock: 20 } });
    expect(player(apply(s, (s) => setOrder(s, 'ore', {}))).orders.ore).toBeUndefined();
  });

  it('goods bought arrive before anyone works', () => {
    // A smelter with power but no ore: buying ore lets it run this season.
    const s = apply(
      blankState(),
      (s) => build(s, at(2, 2), 'depot'),
      (s) => build(s, at(3, 2), 'generator'),
      (s) => build(s, at(4, 2), 'smelter'),
      (s) => setOrder(s, 'ore', { buy: { limit: 999, perSeason: 4, stock: 10 } }),
    );
    expect(forecast(s).status[at(4, 2)]).toEqual({ running: true });
    const next = endTurn(s);
    expect(player(next).lastReport!.produced.alloy).toBe(2);
  });

  it('houses take turns: two sellers share a market that only takes so much', () => {
    const s = apply(blankState(), (s) => build(s, at(2, 2), 'depot'), (s) => setOrder(s, 'alloy', { sell: { limit: 38, perSeason: 0, stock: 0 } }));
    s.tiles[at(2, 2)].stock = { alloy: 20 };
    s.factions.demir = newFaction('demir', 'house', 'House Demir', '#5ad', true, at(30, 20));
    s.factions.demir.orders = { alloy: { sell: { limit: 38, perSeason: 0, stock: 0 } } };
    s.tiles[at(30, 20)].owner = 'demir';
    s.tiles[at(30, 20)].building = 'depot';
    s.tiles[at(30, 20)].stock = { alloy: 20 };
    s.factions.demir.population = 1;
    // Hand-made states: no planner moves, just the market.
    for (const t of s.tiles) if (t.owner === 'varga' && t !== s.tiles[at(2, 2)]) t.owner = null;
    const next = houseSeasonsOnly(s);
    const mine = next.factions.varga.lastReport!.trades.find((t) => t.resource === 'alloy')!.amount;
    const theirs = next.factions.demir.lastReport!.trades.find((t) => t.resource === 'alloy')!.amount;
    expect(Math.abs(mine - theirs)).toBeLessThanOrEqual(1);
    expect(mine + theirs).toBeLessThan(20);
  });

  it('prices drift toward a balance set by what the planet makes and uses', () => {
    expect(balancePrice('alloy', 0, 0)).toBe(40);
    expect(balancePrice('alloy', 60, 0)).toBeLessThan(20);
    expect(balancePrice('alloy', 0, 60)).toBeGreaterThan(80);
    const m = newMarket();
    settlePrices(m, { alloy: 60 }, {});
    expect(m.prices.alloy!).toBeLessThan(40);
    expect(m.made.alloy).toBe(60);
  });

  it('sell orders keep the reserve and respect depot capacity', () => {
    const s = apply(blankState(), (s) => build(s, at(2, 2), 'depot'), (s) => setOrder(s, 'ore', { sell: { limit: 1, perSeason: 0, stock: 5 } }));
    s.tiles[at(2, 2)].stock = { ore: 30 };
    player(s).population = 1;
    const next = endTurn(s);
    expect(player(next).lastReport!.trades.find((t) => t.resource === 'ore')!.amount).toBe(10);
    expect(next.tiles[at(2, 2)].stock.ore).toBe(20);
  });

  it('prices stay positive and keep their history', () => {
    let s = newGame(3);
    for (let k = 0; k < 60; k++) s = endTurn(s);
    for (const p of Object.values(s.market.prices)) expect(p).toBeGreaterThanOrEqual(1);
    expect(s.market.history.alloy!.length).toBe(40);
  });
});

describe('saves', () => {
  it('loads a save from this version', () => {
    const s = newGame(3);
    expect(migrate(structuredClone(s))).toEqual(s);
  });

  it('discards saves from any other version', () => {
    expect(migrate({ version: 99 })).toBeNull();
    expect(migrate({ ...newGame(3), version: SAVE_VERSION - 1 })).toBeNull();
    expect(migrate(null)).toBeNull();
  });
});
