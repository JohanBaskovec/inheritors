import { describe, expect, test } from 'vitest';
import { EVENTS } from '../src/data/events';
import { ROBOTS } from '../src/data/undying';
import { familySeason } from '../src/sim/dynasty';
import { applyEffects } from '../src/sim/effects';
import { choiceBlocked, handleDeath, queueEvent, resolveEvent } from '../src/sim/events';
import { findHeir, head } from '../src/sim/family';
import { newGame } from '../src/sim/mapgen';
import { createRng } from '../src/sim/rng';
import { migrate } from '../src/save/migrate';
import type { GameState } from '../src/sim/state';
import { commanders } from '../src/sim/war';
import { isRobot, partsInStore, undying } from '../src/sim/undying';

const byName = (s: GameState, name: string) => s.characters.find((c) => c.name === name && c.family)!;

/** Mara dies rich, with parts in store, and the succession card is waiting. */
function maraDies(undyingLaw = 'full'): GameState {
  const s = newGame(5);
  s.laws.undying = undyingLaw;
  s.credits = 5000;
  s.tiles[s.landingSite].stock.parts = 40;
  const mara = head(s)!;
  mara.died = s.turn;
  handleDeath(s, mara);
  return s;
}

function choose(s: GameState, label: RegExp): GameState {
  const e = s.events.find((x) => x.defId === 'fate')!;
  const i = e.choices.findIndex((c) => label.test(c.label));
  expect(i).toBeGreaterThanOrEqual(0);
  const r = resolveEvent(s, e.id, i);
  if (!r.ok) throw new Error(r.error);
  return r.state;
}

describe('robot bodies', () => {
  test('bring the dead back, for credits and machine parts', () => {
    const s = choose(maraDies(), /heir leads/);
    const mara = byName(s, 'Mara');
    expect(isRobot(mara)).toBe(true);
    expect(mara.died).toBeNull();
    expect(head(s)!.name).toBe('Tomas');
    expect(s.credits).toBe(5000 - ROBOTS.credits);
    expect(partsInStore(s)).toBe(40 - ROBOTS.parts);
  });

  test('a dead head can keep the house, while the law allows it', () => {
    const s = choose(maraDies(), /keep the house/);
    expect(head(s)!.name).toBe('Mara');
    const limited = maraDies('limited');
    const e = limited.events.find((x) => x.defId === 'fate')!;
    expect(e.choices.some((c) => /keep the house/.test(c.label))).toBe(false);
  });

  test('banned robotics, or no rights for the undying, forbid new bodies; licensing makes them dearer', () => {
    const s = maraDies();
    s.laws.robotics = 'banned';
    const e = s.events.find((x) => x.defId === 'fate')!;
    expect(choiceBlocked(s, e.id, 2)).toMatch(/banned/);
    s.laws.robotics = 'free';
    s.laws.undying = 'none';
    expect(choiceBlocked(s, e.id, 2)).toMatch(/undying/);
  });

  test('the undying do not die of age, but bodies without parts wear out and fail', () => {
    let s = choose(maraDies(), /heir leads/);
    const mara = () => byName(s, 'Mara');
    s.tiles[s.landingSite].stock.parts = 100;
    for (let k = 0; k < 40; k++) familySeason(s, createRng(k));
    expect(isRobot(mara())).toBe(true);
    expect(mara().wear).toBe(40 * ROBOTS.wear);
    s.tiles.forEach((t) => (t.stock.parts = 0));
    const news: string[] = [];
    for (let k = 0; k < 20 && isRobot(mara()); k++) news.push(...familySeason(s, createRng(k)));
    expect(mara().died).not.toBeNull();
    expect(news.join(' ')).toMatch(/failed/);
    expect(s.events.some((e) => e.defId === 'fate' && e.subjectId === mara().id)).toBe(true);
    s = structuredClone(s);
    expect(undying(s).length).toBe(0);
  });

  test('limiting the rights of the undying makes a robot head step down', () => {
    const s = choose(maraDies(), /keep the house/);
    s.army.commanderId = byName(s, 'Mara').id;
    expect(findHeir(s, byName(s, 'Mara').id)!.name).toBe('Tomas');
    applyEffects(s, [{ kind: 'law', lawId: 'undying', option: 'limited' }]);
    expect(head(s)!.name).toBe('Tomas');
    expect(s.army.commanderId).toBe(byName(s, 'Mara').id);
    applyEffects(s, [{ kind: 'law', lawId: 'undying', option: 'none' }]);
    expect(s.army.commanderId).toBeNull();
    expect(commanders(s).some((c) => c.name === 'Mara')).toBe(false);
  });

  test('an heir of 30 grows impatient with an undying head', () => {
    const s = choose(maraDies(), /keep the house/);
    expect(EVENTS.heir_impatient.pick!(s, () => 0)).toBeNull();
    s.turn = 15 * 4 + 4;
    const ctx = EVENTS.heir_impatient.pick!(s, () => 0)!;
    expect(ctx.subjectId).toBe(byName(s, 'Tomas').id);
    const card = queueEvent(s, 'heir_impatient', ctx, createRng(1));
    const refused = resolveEvent(s, card.id, 2);
    if (!refused.ok) throw new Error(refused.error);
    expect(byName(refused.state, 'Tomas').traits).toContain('resentful');
    const stepped = resolveEvent(s, card.id, 0);
    if (!stepped.ok) throw new Error(stepped.error);
    expect(head(stepped.state)!.name).toBe('Tomas');
  });

  test('new campaigns give the undying full rights', () => {
    const s = newGame(5);
    expect(s.laws.undying).toBe('full');
  });
});

test('a version 10 save gains the law of the undying', () => {
  const v10 = structuredClone(newGame(4)) as Partial<GameState> & { version: number };
  v10.version = 10;
  delete v10.laws!.undying;
  const m = migrate(v10)!;
  expect(m.version).toBe(11);
  expect(m.laws.undying).toBe('full');
});
