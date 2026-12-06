import { describe, expect, it } from 'vitest';
import { canUpgrade } from '../src/sim/actions';
import { newGame } from '../src/sim/mapgen';
import { recipeAt } from '../src/sim/recipe';
import { endTurn } from '../src/sim/turn';
import { migrate } from '../src/save/migrate';
import { apply, at, blankState, build, setOrder, upgrade } from './helpers';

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
    expect(next.status[mine]).toEqual({ running: true });
    expect(next.status[at(6, 5)]).toEqual({ running: false, reason: 'needs 2 crew, 0 free' });
    expect(next.lastReport!.colonists.employed).toBe(3);
  });

  it('habitats need no crew', () => {
    const s = apply(blankState({ population: 0 }), (s) => build(s, at(2, 2), 'habitat'));
    expect(endTurn(s).lastReport!.stopped).toEqual([]);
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
    expect(up.credits).toBe(s.credits - 25);
  });

  it('mechanized halves crew, adds power and output', () => {
    const { s, mine } = mineSite();
    s.tiles[mine].tier = 'mechanized';
    expect(recipeAt(s, mine)).toMatchObject({ crew: 1, inputs: { power: 3 }, outputs: { ore: 6 }, pollution: 1 });
    expect(endTurn(s).lastReport!.produced.ore).toBe(6);
  });

  it('automated needs no crew but uses a machine part each season', () => {
    const { s, mine } = mineSite();
    s.tiles[mine].tier = 'automated';
    expect(recipeAt(s, mine)).toMatchObject({ crew: 0, inputs: { power: 4, parts: 1 }, outputs: { ore: 8 } });
    expect(endTurn(s).status[mine]).toEqual({ running: false, reason: 'needs 1 machine parts, has 0' });
    s.tiles[at(4, 5)].stock = { parts: 1 };
    const next = endTurn(s);
    expect(next.status[mine]).toEqual({ running: true });
    expect(next.pollution).toBe(3);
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
    expect(next.lastReport!.colonists).toMatchObject({ foodNeeded: 4, foodEaten: 4, born: 1 });
    expect(next.tiles[at(2, 2)].stock.food).toBe(16);
    expect(next.population).toBe(9);
  });

  it('leave and lose mood when hungry', () => {
    const s = apply(blankState({ population: 8 }), (s) => build(s, at(2, 2), 'habitat'));
    const next = endTurn(s);
    expect(next.lastReport!.colonists.left).toBe(2);
    expect(next.population).toBe(6);
    expect(next.mood).toBeLessThan(60);
  });

  it('strike when mood is low', () => {
    const s = apply(blankState({ population: 8 }), (s) => build(s, at(2, 2), 'generator'));
    s.mood = 30;
    expect(endTurn(s).lastReport!.colonists).toMatchObject({ striking: true, workers: 6 });
  });
});

describe('market', () => {
  it('selling lowers the price, buying raises it', () => {
    // Same random wander in every run, so only the trades differ.
    const base = apply(blankState(), (s) => build(s, at(2, 2), 'depot'));
    const quiet = endTurn(base);

    const s = apply(base, (s) => setOrder(s, 'alloy', { mode: 'sell', amount: 0 }));
    s.tiles[at(2, 2)].stock = { alloy: 10 };
    const sold = endTurn(s);
    expect(sold.lastReport!.trades).toContainEqual({ resource: 'alloy', amount: 10, price: 40 });
    expect(sold.market.prices.alloy!).toBeLessThan(quiet.market.prices.alloy! - 2);

    const b = apply(base, (s) => setOrder(s, 'food', { mode: 'buy', amount: 8 }));
    const bought = endTurn(b);
    expect(bought.lastReport!.trades).toContainEqual({ resource: 'food', amount: -8, price: 12 });
    expect(bought.credits).toBe(1000 - 60 - 96);
    expect(bought.market.prices.food!).toBeGreaterThan(quiet.market.prices.food! + 0.5);
  });

  it('sell orders keep the reserve and respect depot capacity', () => {
    const s = apply(blankState(), (s) => build(s, at(2, 2), 'depot'), (s) => setOrder(s, 'ore', { mode: 'sell', amount: 5 }));
    s.tiles[at(2, 2)].stock = { ore: 30 };
    s.population = 1;
    const next = endTurn(s);
    expect(next.lastReport!.trades.find((t) => t.resource === 'ore')!.amount).toBe(10);
    expect(next.tiles[at(2, 2)].stock.ore).toBe(20);
  });

  it('prices stay positive and wander over time', () => {
    let s = newGame(3);
    for (let k = 0; k < 60; k++) s = endTurn(s);
    for (const p of Object.values(s.market.prices)) expect(p).toBeGreaterThanOrEqual(1);
    expect(s.market.history.alloy!.length).toBe(40);
  });
});

describe('save migration', () => {
  it('upgrades a version 1 save', () => {
    const v1 = structuredClone(newGame(5)) as unknown as Record<string, unknown>;
    v1.version = 1;
    for (const k of ['rngState', 'population', 'mood', 'pollution', 'market']) delete v1[k];
    const tiles = v1.tiles as Record<string, unknown>[];
    for (const t of tiles) delete t.tier;
    const m = migrate(v1)!;
    expect(m.version).toBe(10);
    expect(m.population).toBe(8);
    expect(m.tiles.every((t) => t.tier === 'manual')).toBe(true);
    expect(() => endTurn(m)).not.toThrow();
  });

  it('refuses saves from a newer version', () => {
    expect(migrate({ version: 99 })).toBeNull();
  });
});
