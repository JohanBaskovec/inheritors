import { describe, expect, test } from 'vitest';
import { canPause, setPaused } from '../src/sim/actions';
import { forecast } from '../src/sim/forecast';
import { newGame } from '../src/sim/mapgen';
import { endTurn } from '../src/sim/turn';
import { playBot } from './bot';
import { apply, at, blankState, build } from './helpers';

describe('season forecast', () => {
  test('matches what the season really does, every season of real games', () => {
    let checked = 0;
    for (const seed of [1, 2, 3]) {
      playBot(seed, 24, newGame(seed), (s) => {
        const f = forecast(s);
        const real = endTurn(s);
        const running = (st: typeof f.status) => Object.fromEntries(Object.entries(st).map(([i, v]) => [i, v.running]));
        expect(running(f.status)).toEqual(running(real.status));
        expect(f.produced).toEqual(real.lastReport!.produced);
        expect(f.employed).toBe(real.lastReport!.colonists.employed);
        expect(f.foodEaten).toBe(real.lastReport!.colonists.foodEaten);
        checked++;
      });
    }
    expect(checked).toBe(72);
  });

  test('a building without power shows up before the season ends', () => {
    const s = apply(blankState({ rock: [at(5, 5)] }), (x) => build(x, at(5, 5), 'mine'));
    const f = forecast(s);
    expect(f.status[at(5, 5)].running).toBe(false);
    expect(f.status[at(5, 5)].reason).toMatch(/power/);
    const powered = apply(s, (x) => build(x, at(6, 5), 'generator'));
    const g = forecast(powered);
    expect(g.status[at(5, 5)].running).toBe(true);
    expect(g.netOf.get(at(5, 5))!.flow.total('power')).toBeGreaterThanOrEqual(0);
  });

  test('the forecast is worked out once per state', () => {
    const s = newGame(4);
    expect(forecast(s)).toBe(forecast(s));
  });

  test('a paused building frees its crew and makes nothing', () => {
    const s = apply(blankState({ rock: [at(5, 5)], population: 3 }), (x) => build(x, at(6, 5), 'generator'), (x) => build(x, at(5, 5), 'mine'));
    expect(forecast(s).employed).toBe(3);
    const r = setPaused(s, at(5, 5), true);
    expect(r.ok).toBe(true);
    const p = (r as { state: typeof s }).state;
    const f = forecast(p);
    expect(f.status[at(5, 5)]).toMatchObject({ running: false, paused: true });
    expect(f.employed).toBe(1);
    expect(f.produced.ore ?? 0).toBe(0);
    expect(f.stopped.length).toBe(0);
    expect(endTurn(p).lastReport!.produced.ore ?? 0).toBe(0);
    expect(canPause(s, at(9, 9))).toBeTruthy();
  });
});
