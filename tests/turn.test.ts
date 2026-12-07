import { player } from '../src/sim/factions';
import { describe, expect, it } from 'vitest';
import type { GameState } from '../src/sim/state';
import { endTurn } from '../src/sim/turn';
import { apply, at, blankState, build, buildRoad, demolish } from './helpers';

/** Generator, mine, smelter and depot in a tight cluster: one network. */
function chain(population = 20): GameState {
  const mine = at(5, 5);
  return apply(
    blankState({ rock: [mine], population }),
    (s) => build(s, at(4, 5), 'generator'),
    (s) => build(s, mine, 'mine'),
    (s) => build(s, at(6, 5), 'smelter'),
    (s) => build(s, at(7, 5), 'depot'),
  );
}

describe('building', () => {
  it('charges the cost and checks terrain and credits', () => {
    const s = blankState({ rock: [at(1, 1)], ice: [at(3, 3)], credits: 100 });
    expect(build(s, at(2, 2), 'mine')).toEqual({ ok: false, error: 'Needs rock, crater or volcanic ground' });
    expect(build(s, at(1, 1), 'generator')).toEqual({ ok: false, error: 'Needs plains, highlands, dust flats, tundra or volcanic ground' });
    expect(build(s, at(2, 2), 'purifier')).toEqual({ ok: false, error: 'Needs ice, tundra or marsh' });
    expect(build(s, at(2, 2), 'smelter').ok).toBe(false);
    const r = build(s, at(1, 1), 'mine');
    expect(r.ok && player(r.state).credits).toBe(50);
  });

  it('does not change the original state', () => {
    const s = blankState();
    build(s, at(2, 2), 'generator');
    expect(s.tiles[at(2, 2)].building).toBeNull();
    expect(player(s).credits).toBe(1000);
  });

  it('demolish refunds half and keeps stored goods in the network', () => {
    let s = apply(blankState(), (s) => build(s, at(2, 2), 'smelter'), (s) => build(s, at(3, 2), 'generator'));
    s.tiles[at(2, 2)].stock = { ore: 7 };
    s = apply(s, (s) => demolish(s, at(2, 2)));
    expect(player(s).credits).toBe(1000 - 200 + 60);
    expect(s.tiles[at(2, 2)].building).toBeNull();
    expect(s.tiles[at(3, 2)].stock).toEqual({ ore: 7 });
  });
});

describe('a season', () => {
  it('runs the full chain and sells alloy in the same season', () => {
    const s = endTurn(chain());
    const r = player(s).lastReport!;
    expect(r.produced).toEqual({ power: 6, ore: 4, alloy: 2 });
    expect(r.trades).toEqual([{ resource: 'alloy', amount: 2, price: 40 }]);
    expect(player(s).credits).toBe(1000 - 310 + 80);
    expect(r.finished).toEqual(['generator', 'mine', 'smelter', 'depot']);
    expect(r.stopped).toEqual([]);
    expect(s.turn).toBe(1);
    expect(player(s).builtThisTurn).toEqual([]);
  });

  it('is deterministic', () => {
    let a = chain();
    let b = chain();
    for (let k = 0; k < 20; k++) {
      a = endTurn(a);
      b = endTurn(b);
    }
    expect(a).toEqual(b);
  });

  it('stops a building with a reason when power is short', () => {
    const s = apply(chain(), (s) => demolish(s, at(4, 5)));
    const next = endTurn(s);
    expect(player(next).status[at(5, 5)]).toEqual({ running: false, reason: 'needs 2 power, has 0' });
    expect(player(next).status[at(6, 5)]).toEqual({ running: false, reason: 'needs 3 power, has 0' });
  });

  it('does not share goods between unconnected buildings', () => {
    const mine = at(2, 2);
    const s = apply(
      blankState({ rock: [mine] }),
      (s) => build(s, at(3, 2), 'generator'),
      (s) => build(s, mine, 'mine'),
      (s) => build(s, at(10, 2), 'generator'),
      (s) => build(s, at(11, 2), 'smelter'),
    );
    const next = endTurn(s);
    expect(player(next).status[at(11, 2)]).toEqual({ running: false, reason: 'needs 4 ore, has 0' });
  });

  it('connects distant buildings with roads', () => {
    const mine = at(2, 2);
    let s = apply(
      blankState({ rock: [mine] }),
      (s) => build(s, at(3, 2), 'generator'),
      (s) => build(s, mine, 'mine'),
      (s) => build(s, at(8, 2), 'generator'),
      (s) => build(s, at(9, 2), 'smelter'),
    );
    for (let col = 4; col <= 7; col++) s = apply(s, (s) => buildRoad(s, at(col, 2)));
    expect(player(s).credits).toBe(1000 - 330 - 40);
    expect(player(endTurn(s)).status[at(9, 2)]).toEqual({ running: true });
  });

  it('stores leftovers up to the cap and wastes the rest', () => {
    const mine = at(5, 5);
    let s = apply(
      blankState({ rock: [mine], population: 3 }),
      (s) => build(s, at(4, 5), 'generator'),
      (s) => build(s, mine, 'mine'),
    );
    s.tiles[at(4, 5)].stock = { food: 50 };
    for (let k = 0; k < 13; k++) s = endTurn(s);
    expect(s.tiles[at(4, 5)].stock.ore).toBe(50);
    expect(player(s).lastReport!.wasted).toEqual({ ore: 2 });
    expect(s.tiles[at(4, 5)].stock.power).toBeUndefined();
  });

  it('records when the credits goal is reached', () => {
    const s = chain();
    player(s).credits = 4950;
    const next = endTurn(s);
    expect(next.goalReachedTurn).toBe(1);
    expect(player(next).lastReport!.goalReachedThisSeason).toBe(true);
  });
});
