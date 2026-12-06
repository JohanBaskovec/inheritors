import { describe, expect, it } from 'vitest';
import { build, buildRoad, demolish } from '../src/sim/actions';
import { toIndex } from '../src/sim/hex';
import type { GameState } from '../src/sim/state';
import { endTurn } from '../src/sim/turn';
import { blankState } from './helpers';

const at = (col: number, row: number) => toIndex({ col, row }, 20);

function apply(state: GameState, ...steps: ((s: GameState) => ReturnType<typeof build>)[]) {
  for (const step of steps) {
    const r = step(state);
    if (!r.ok) throw new Error(r.error);
    state = r.state;
  }
  return state;
}

/** Generator, mine, smelter and depot in a tight cluster: one network. */
function chain(): GameState {
  const mine = at(5, 5);
  return apply(
    blankState([mine]),
    (s) => build(s, at(4, 5), 'generator'),
    (s) => build(s, mine, 'mine'),
    (s) => build(s, at(6, 5), 'smelter'),
    (s) => build(s, at(7, 5), 'depot'),
  );
}

describe('building', () => {
  it('charges the cost and checks terrain and credits', () => {
    const s = blankState([at(1, 1)], 100);
    expect(build(s, at(2, 2), 'mine')).toEqual({ ok: false, error: 'Needs rock' });
    expect(build(s, at(1, 1), 'generator')).toEqual({ ok: false, error: 'Needs plains' });
    expect(build(s, at(2, 2), 'smelter').ok).toBe(false);
    const r = build(s, at(1, 1), 'mine');
    expect(r.ok && r.state.credits).toBe(50);
  });

  it('does not change the original state', () => {
    const s = blankState();
    build(s, at(2, 2), 'generator');
    expect(s.tiles[at(2, 2)].building).toBeNull();
    expect(s.credits).toBe(1000);
  });

  it('demolish refunds half', () => {
    const s = apply(blankState(), (s) => build(s, at(2, 2), 'smelter'), (s) => demolish(s, at(2, 2)));
    expect(s.credits).toBe(1000 - 120 + 60);
    expect(s.tiles[at(2, 2)].building).toBeNull();
  });
});

describe('a season', () => {
  it('runs the full chain and sells alloy in the same season', () => {
    const s = endTurn(chain());
    const r = s.lastReport!;
    expect(r.produced).toEqual({ power: 6, ore: 4, alloy: 2 });
    expect(r.sold).toEqual([{ resource: 'alloy', amount: 2, price: 40, earned: 80 }]);
    expect(s.credits).toBe(1000 - 310 + 80);
    expect(r.finished).toEqual(['generator', 'mine', 'smelter', 'depot']);
    expect(r.stopped).toEqual([]);
    expect(s.turn).toBe(1);
    expect(s.builtThisTurn).toEqual([]);
  });

  it('stops a building with a reason when power is short', () => {
    const s = apply(chain(), (s) => demolish(s, at(4, 5)));
    const next = endTurn(s);
    expect(next.status[at(5, 5)]).toEqual({ running: false, reason: 'needs 2 power, has 0' });
    expect(next.status[at(6, 5)]).toEqual({ running: false, reason: 'needs 3 power, has 0' });
  });

  it('does not share goods between unconnected buildings', () => {
    const mine = at(2, 2);
    const s = apply(
      blankState([mine]),
      (s) => build(s, at(3, 2), 'generator'),
      (s) => build(s, mine, 'mine'),
      (s) => build(s, at(10, 2), 'generator'),
      (s) => build(s, at(11, 2), 'smelter'),
    );
    const next = endTurn(s);
    expect(next.status[at(11, 2)]).toEqual({ running: false, reason: 'needs 4 ore, has 0' });
  });

  it('connects distant buildings with roads', () => {
    const mine = at(2, 2);
    let s = apply(
      blankState([mine]),
      (s) => build(s, at(3, 2), 'generator'),
      (s) => build(s, mine, 'mine'),
      (s) => build(s, at(8, 2), 'generator'),
      (s) => build(s, at(9, 2), 'smelter'),
    );
    for (let col = 4; col <= 7; col++) s = apply(s, (s) => buildRoad(s, at(col, 2)));
    expect(s.credits).toBe(1000 - 330 - 40);
    expect(endTurn(s).status[at(9, 2)]).toEqual({ running: true });
  });

  it('stores leftovers up to the cap and wastes the rest', () => {
    const mine = at(5, 5);
    let s = apply(blankState([mine]), (s) => build(s, at(4, 5), 'generator'), (s) => build(s, mine, 'mine'));
    for (let k = 0; k < 13; k++) s = endTurn(s);
    expect(s.tiles[at(4, 5)].stock).toEqual({ ore: 50 });
    expect(s.lastReport!.wasted).toEqual({ ore: 2 });
  });

  it('keeps stored ore for the next season', () => {
    const mine = at(5, 5);
    let s = apply(blankState([mine]), (s) => build(s, at(4, 5), 'generator'), (s) => build(s, mine, 'mine'));
    s = endTurn(s);
    expect(s.tiles[at(4, 5)].stock).toEqual({ ore: 4 });
    // Power is not storable.
    expect(s.tiles[at(4, 5)].stock.power).toBeUndefined();
  });

  it('records when the credits goal is reached', () => {
    const s = chain();
    s.credits = 4950;
    const next = endTurn(s);
    expect(next.goalReachedTurn).toBe(1);
    expect(next.lastReport!.goalReachedThisSeason).toBe(true);
  });
});
