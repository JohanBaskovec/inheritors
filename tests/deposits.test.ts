import { describe, expect, it } from 'vitest';
import { DEPOSITS } from '../src/data/deposits';
import { canSalvage, salvage, survey } from '../src/sim/actions';
import { knows, placeDeposits } from '../src/sim/deposits';
import { neighbors } from '../src/sim/hex';
import { newGame } from '../src/sim/mapgen';
import { recipeAt } from '../src/sim/recipe';
import { apply, at, blankState, build, player } from './helpers';

describe('richness, rare finds and surveying', () => {
  it('a survey costs credits and reveals the hex and its neighbours', () => {
    const s = blankState();
    const here = at(10, 10);
    expect(knows(s, here, 'varga')).toBe(false);
    const next = apply(s, (s) => survey(s, here));
    expect(player(next).credits).toBe(1000 - DEPOSITS.surveyCost);
    for (const i of [here, ...neighbors(here, s.width, s.height)]) expect(knows(next, i, 'varga')).toBe(true);
    expect(knows(next, at(14, 10), 'varga')).toBe(false);
    expect(survey(next, here)).toEqual({ ok: false, error: 'Already surveyed' });
  });

  it('rich ground makes more and poor ground less, for mines', () => {
    const [a, b, c] = [at(3, 3), at(6, 3), at(9, 3)];
    const s = blankState({ rock: [a, b, c] });
    s.tiles[b].rich = 'rich';
    s.tiles[c].rich = 'poor';
    const built = apply(s, (s) => build(s, a, 'mine'), (s) => build(s, b, 'mine'), (s) => build(s, c, 'mine'));
    expect(recipeAt(built, a).outputs.ore).toBe(4);
    expect(recipeAt(built, b).outputs.ore).toBe(6);
    expect(recipeAt(built, c).outputs.ore).toBe(3);
  });

  it('an extractor needs a surveyed deposit and makes its rare good', () => {
    const here = at(5, 5);
    const s = blankState();
    expect(build(s, here, 'extractor')).toEqual({ ok: false, error: 'Needs a surveyed rare deposit' });
    s.tiles[here].rare = 'crystal';
    expect(build(s, here, 'extractor').ok).toBe(false);
    const built = apply(s, (s) => survey(s, here), (s) => build(s, here, 'extractor'));
    expect(recipeAt(built, here).outputs).toEqual({ crystal: DEPOSITS.extractorOutput });
  });

  it('a wreck is salvaged once, for credits, parts and a page of the chronicle', () => {
    const here = at(5, 5);
    let s = apply(blankState(), (s) => build(s, at(6, 5), 'generator'));
    s.tiles[here].rare = 'wreck';
    expect(canSalvage(s, here)).toBe('No known wreck here');
    s = apply(s, (s) => survey(s, here));
    const before = player(s).credits;
    const lines = s.chronicle.length;
    s = apply(s, (s) => salvage(s, here));
    expect(player(s).credits).toBe(before + DEPOSITS.salvageCredits - DEPOSITS.salvageCost);
    expect(s.tiles[at(6, 5)].stock.parts).toBe(DEPOSITS.salvageParts);
    expect(s.chronicle.length).toBe(lines + 1);
    expect(canSalvage(s, here)).toBe('No known wreck here');
  });

  it('places every rare find on its own ground, away from landing sites', () => {
    for (const seed of [1, 2, 3]) {
      const s = newGame(seed);
      const counts: Record<string, number> = {};
      s.tiles.forEach((t) => {
        if (!t.rare) return;
        counts[t.rare] = (counts[t.rare] ?? 0) + 1;
        expect(t.terrain).not.toBe('forest');
        if (t.rare !== 'wreck') expect(DEPOSITS.rare[t.rare].terrain).toContain(t.terrain);
      });
      for (const [id, def] of Object.entries(DEPOSITS.rare)) expect(counts[id] ?? 0, `${seed} ${id}`).toBeLessThanOrEqual(def.count);
      expect(Object.values(counts).reduce((a, b) => a + b, 0)).toBeGreaterThan(10);
    }
  });

  it('places deposits the same way for the same seed', () => {
    const a = blankState();
    const b = blankState();
    placeDeposits(a);
    placeDeposits(b);
    expect(a.tiles).toEqual(b.tiles);
  });
});
