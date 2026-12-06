import { describe, expect, it } from 'vitest';
import { CONFIG } from '../src/data/config';
import { distance, toCoord } from '../src/sim/hex';
import { newGame } from '../src/sim/mapgen';

describe('map generation', () => {
  it('is deterministic for a seed', () => {
    expect(newGame(42)).toEqual(newGame(42));
    expect(newGame(42).tiles).not.toEqual(newGame(43).tiles);
  });

  it('starts with a generator, food, colonists and rock and ice near the landing site', () => {
    for (let seed = 1; seed <= 50; seed++) {
      const g = newGame(seed);
      expect(g.credits).toBe(600);
      expect(g.population).toBe(8);
      expect(g.tiles[g.landingSite].building).toBe('generator');
      expect(g.tiles[g.landingSite].stock.food).toBe(30);
      const here = toCoord(g.landingSite, g.width);
      for (const need of CONFIG.landingNear) {
        const near = g.tiles.filter(
          (t, i) => t.terrain === need.terrain && distance(here, toCoord(i, g.width)) <= need.radius,
        );
        expect(near.length, `seed ${seed} ${need.terrain}`).toBeGreaterThanOrEqual(need.min);
      }
    }
  });

  it('uses all four terrain types, Weave forest included', () => {
    const terrains = new Set(newGame(7).tiles.map((t) => t.terrain));
    expect(terrains).toEqual(new Set(['plains', 'rock', 'ice', 'forest']));
  });
});
