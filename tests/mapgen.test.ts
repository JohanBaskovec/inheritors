import { describe, expect, it } from 'vitest';
import { CONFIG } from '../src/data/config';
import { distance, toCoord } from '../src/sim/hex';
import { newGame } from '../src/sim/mapgen';

describe('map generation', () => {
  it('is deterministic for a seed', () => {
    expect(newGame(42)).toEqual(newGame(42));
    expect(newGame(42).tiles).not.toEqual(newGame(43).tiles);
  });

  it('starts with a generator, credits and rock near the landing site', () => {
    for (let seed = 1; seed <= 50; seed++) {
      const g = newGame(seed);
      expect(g.credits).toBe(500);
      expect(g.tiles[g.landingSite].building).toBe('generator');
      const here = toCoord(g.landingSite, g.width);
      const rock = g.tiles.filter(
        (t, i) => t.terrain === 'rock' && distance(here, toCoord(i, g.width)) <= CONFIG.landingRockRadius,
      );
      expect(rock.length).toBeGreaterThanOrEqual(CONFIG.landingRockMin);
    }
  });

  it('uses all three terrain types', () => {
    const terrains = new Set(newGame(7).tiles.map((t) => t.terrain));
    expect(terrains).toEqual(new Set(['plains', 'rock', 'ice']));
  });
});
