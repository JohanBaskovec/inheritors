import { TERRAIN_IDS } from '../src/data/terrain';
import { player } from '../src/sim/factions';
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
      expect(player(g).credits).toBe(600);
      expect(player(g).population).toBe(8);
      expect(g.tiles[player(g).capital].building).toBe('generator');
      expect(g.tiles[player(g).capital].stock.food).toBe(30);
      const here = toCoord(player(g).capital, g.width);
      for (const need of CONFIG.landingNear) {
        const near = g.tiles.filter(
          (t, i) => t.terrain === need.terrain && distance(here, toCoord(i, g.width)) <= need.radius,
        );
        expect(near.length, `seed ${seed} ${need.terrain}`).toBeGreaterThanOrEqual(need.min);
      }
    }
  });

  it('uses every terrain type, Weave forest included', () => {
    const terrains = new Set([1, 2, 3, 7].flatMap((seed) => newGame(seed).tiles.map((t) => t.terrain)));
    expect(terrains).toEqual(new Set(TERRAIN_IDS));
  });
});
