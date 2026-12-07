import { classicGame } from './helpers';
import { rival } from '../src/sim/rivals';
import { player } from '../src/sim/factions';
import { describe, expect, test } from 'vitest';
import { EVENTS } from '../src/data/events';
import { SCHEME_BY_ID } from '../src/data/schemes';
import type { Effect } from '../src/sim/effects';
import { queueEvent, resolveEvent } from '../src/sim/events';
import { findHeir, head } from '../src/sim/family';
import { createRng } from '../src/sim/rng';
import { rivalHead, rivalSeats } from '../src/sim/rivals';
import { canScheme, planScheme, schemeOdds } from '../src/sim/schemes';
import type { GameState } from '../src/sim/state';

function rich(seed = 4): GameState {
  const s = classicGame(seed);
  player(s).credits = 2000;
  player(s).influence = 50;
  return s;
}

/** Plans a scheme and forces its dice: works, found out. */
function plotted(s: GameState, scheme: string, house: string, works: boolean, caught: boolean): GameState {
  const r = planScheme(s, scheme, house);
  if (!r.ok) throw new Error(r.error);
  const card = r.state.events[0];
  for (const e of card.choices[0].effects) {
    if (e.kind !== 'chance') continue;
    e.roll = works ? 0 : 0.999;
    for (const inner of [...e.success, ...e.failure] as Effect[]) if (inner.kind === 'chance') inner.roll = caught ? 0 : 0.999;
  }
  const done = resolveEvent(r.state, card.id, 0);
  if (!done.ok) throw new Error(done.error);
  return done.state;
}

describe('schemes', () => {
  test('gifts always work and warm a house', () => {
    const s = rich();
    const after = plotted(s, 'gifts', 'okafor', true, false);
    expect(after.houses.okafor.opinion).toBe(s.houses.okafor.opinion + 10);
    expect(player(after).credits).toBe(player(s).credits - SCHEME_BY_ID.gifts.credits);
  });

  test('a skilled head plots better; a paranoid target is harder', () => {
    const s = rich();
    const base = schemeOdds(s, 'sabotage', 'demir').success;
    head(s)!.skills.intrigue = 15;
    expect(schemeOdds(s, 'sabotage', 'demir').success).toBeGreaterThan(base);
    const skilled = schemeOdds(s, 'sabotage', 'demir').success;
    rivalHead(s, 'demir')!.traits = ['paranoid'];
    expect(schemeOdds(s, 'sabotage', 'demir').success).toBeLessThan(skilled);
  });

  test('one scheme per house per season', () => {
    const s = rich();
    const r = planScheme(s, 'rumours', 'sato');
    expect(r.ok).toBe(true);
    if (!r.ok) return;
    const called = resolveEvent(r.state, r.state.events[0].id, 1);
    expect(called.ok).toBe(true);
    if (!called.ok) return;
    expect(canScheme(called.state, 'rumours', 'sato')).toMatch(/this season/);
    expect(canScheme(called.state, 'rumours', 'okafor')).toBeNull();
  });

  test('rumours cost a house a seat for a year', () => {
    const s = rich();
    rival(s, 'sato')!.credits = 3100; // 3 seats
    const seats = rivalSeats(s, 'sato');
    const after = plotted(s, 'rumours', 'sato', true, false);
    expect(rival(after, 'sato')!.scandal).toBe(4);
    expect(rivalSeats(after, 'sato')).toBe(seats - 1);
    expect(after.houses.sato.opinion).toBe(s.houses.sato.opinion);
  });

  test('a failed and exposed sabotage hands them a claim on you', () => {
    const s = rich();
    const after = plotted(s, 'sabotage', 'demir', false, true);
    expect(rival(after, 'demir')!.credits).toBe(rival(s, 'demir')!.credits);
    expect(after.grievances).toContain('demir');
    expect(after.houses.demir.opinion).toBeLessThan(s.houses.demir.opinion);
    expect(after.houses.okafor.opinion).toBeLessThan(s.houses.okafor.opinion);
  });

  test('an accident kills the head of a house', () => {
    const s = rich();
    const old = rival(s, 'lindqvist')!.headId;
    const heir = findHeir(s, old!)!.id;
    const after = plotted(s, 'accident', 'lindqvist', true, false);
    expect(after.characters.find((c) => c.id === old)!.died).not.toBeNull();
    expect(rival(after, 'lindqvist')!.headId).toBe(heir);
  });

  test('the shown odds are the same whether or not it will work', () => {
    const s = rich();
    const a = planScheme(s, 'sabotage', 'okafor');
    const s2 = rich();
    s2.rngState = 12345;
    const b = planScheme(s2, 'sabotage', 'okafor');
    if (!a.ok || !b.ok) throw new Error('plan failed');
    const note = (st: GameState) => st.events[0].choices[0].effects.find((e) => e.kind === 'note');
    expect(note(a.state)).toEqual(note(b.state));
  });
});

test('proof of arson gives you a claim', () => {
  const s = rich();
  s.houses.demir.opinion = -50;
  s.tiles[player(s).capital].stock = { food: 30 };
  const card = queueEvent(s, 'arson', { houseId: 'demir' }, createRng(1));
  const chance = card.choices[0].effects.find((e) => e.kind === 'chance')!;
  if (chance.kind === 'chance') chance.roll = 0;
  const r = resolveEvent(s, card.id, 0);
  expect(r.ok).toBe(true);
  if (!r.ok) return;
  expect(r.state.claims).toContain('demir');
  expect(r.state.tiles[player(s).capital].stock.food).toBe(20);
  expect(EVENTS.smear.pick!(r.state, () => 0)).toEqual({ houseId: 'demir' });
});
