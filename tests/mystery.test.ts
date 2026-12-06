import { describe, expect, test } from 'vitest';
import { MYSTERY } from '../src/data/mystery';
import { resolveEvent } from '../src/sim/events';
import { newGame } from '../src/sim/mapgen';
import { createRng } from '../src/sim/rng';
import { migrate } from '../src/save/migrate';
import { covenantBlocked, mysterySeason, pathFor, weaveDead } from '../src/sim/mystery';
import { canCommune, exposureGain } from '../src/sim/spores';
import type { GameState } from '../src/sim/state';
import { canClear, forestCount } from '../src/sim/weave';

/** Runs mystery seasons until a chapter card opens, and resolves it with the given choice. */
function advance(s: GameState, choice = 0, seasons = 80): GameState {
  for (let k = 0; k < seasons; k++) {
    s.turn++;
    mysterySeason(s, createRng(k));
    const card = s.events.find((e) => e.defId.startsWith('mystery_'));
    if (card) {
      const r = resolveEvent(s, card.id, choice);
      if (!r.ok) throw new Error(r.error);
      return r.state;
    }
  }
  throw new Error('no chapter began');
}

function touchHead(s: GameState) {
  s.characters.find((c) => c.id === s.headId)!.traits.push('touched');
}

describe('the mystery of the Weave', () => {
  test('its chapters unfold in order', () => {
    let s = newGame(3);
    s = advance(s);
    expect(s.mystery.chapter).toBe(1);
    expect(s.turn).toBe(MYSTERY.dreamsByTurn);
    s.weave.communedTurn = s.turn;
    s = advance(s);
    expect(s.mystery.chapter).toBe(2);
    s = advance(s);
    expect(s.mystery.chapter).toBe(3);
    expect(s.turn).toBeGreaterThanOrEqual(MYSTERY.heartTurn);
    expect(s.tiles[s.mystery.heart!].terrain).toBe('forest');
    expect(canClear(s, s.mystery.heart!, true)).toMatch(/heart/);
    s = advance(s, 3);
    expect(s.mystery.chapter).toBe(4);
    expect(s.mystery.ending).toBeNull();
    // Walking away: it asks again a year later.
    const before = s.turn;
    s = advance(s, 3);
    expect(s.turn - before).toBe(MYSTERY.askAgain);
  });

  test('what it remembers decides what it asks', () => {
    expect(pathFor(0)).toBe('partnership');
    expect(pathFor(MYSTERY.atonementAt)).toBe('atonement');
    expect(pathFor(MYSTERY.reckoningAt)).toBe('reckoning');
  });

  test('the covenant needs trust and a Touched voice', () => {
    const s = newGame(3);
    s.mystery = { chapter: 4, since: 0, path: 'partnership', heart: null, ending: null, endingTurn: null };
    s.weave.attitude = 50;
    expect(covenantBlocked(s)).toMatch(/Touched/);
    touchHead(s);
    expect(covenantBlocked(s)).toBeNull();
    s.mystery.path = 'reckoning';
    expect(covenantBlocked(s)).toMatch(/trust/);
  });

  function finale(choice: number, prep: (s: GameState) => void): GameState {
    const s = newGame(3);
    s.turn = 60;
    s.mystery = { chapter: 3, since: 0, path: 'partnership', heart: s.tiles.findIndex((t) => t.terrain === 'forest'), ending: null, endingTurn: null };
    prep(s);
    return advance(s, choice);
  }

  test('the covenant binds the Weave to your house', () => {
    const s = finale(0, (x) => {
      x.weave.attitude = 45;
      touchHead(x);
    });
    expect(s.mystery.ending).toBe('covenant');
    expect(s.weave.attitude).toBeGreaterThanOrEqual(60);
    expect(s.weave.pactUntil).toBeGreaterThan(s.turn + 100);
  });

  test('the last fire kills the Weave, and its forest withers', () => {
    let s = finale(1, (x) => {
      x.army.troops = MYSTERY.fireTroops;
      x.credits = 1000;
    });
    expect(s.mystery.ending).toBe('last_fire');
    expect(weaveDead(s)).toBe(true);
    expect(s.army.troops).toBe(0);
    expect(s.spores.colony).toBe(0);
    expect(canCommune(s)).toMatch(/silent/);
    expect(exposureGain(s)).toBe(0);
    const forests = forestCount(s);
    mysterySeason(s, createRng(1));
    expect(forestCount(s)).toBe(forests - MYSTERY.witherPerSeason);
    s = structuredClone(s);
  });

  test('the green dream makes the family Touched', () => {
    const s = finale(2, (x) => {
      x.spores.colony = MYSTERY.dreamSpores;
    });
    expect(s.mystery.ending).toBe('green_dream');
    expect(s.characters.filter((c) => c.family && c.died === null).every((c) => c.traits.includes('touched'))).toBe(true);
  });
});

test('a version 11 save gains the mystery', () => {
  const v11 = structuredClone(newGame(4)) as Partial<GameState> & { version: number };
  v11.version = 11;
  delete v11.mystery;
  const m = migrate(v11)!;
  expect(m.version).toBe(12);
  expect(m.mystery.chapter).toBe(0);
});
