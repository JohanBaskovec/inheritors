import { describe, expect, it } from 'vitest';
import { LAND } from '../src/data/land';
import { survey } from '../src/sim/actions';
import { newFaction } from '../src/sim/factions';
import { explored, fogged, look, sightOf, visible } from '../src/sim/fog';
import { newGame } from '../src/sim/mapgen';
import { endTurn } from '../src/sim/turn';
import { at, blankState } from './helpers';

/** Your land is one hex, your capital, at (5, 5); a rival house holds a smelter at (8, 5). */
function fogState() {
  const s = blankState();
  s.tiles.forEach((t) => (t.owner = null));
  s.tiles[at(5, 5)].owner = 'varga';
  s.factions.varga.capital = at(5, 5);
  s.factions.demir = newFaction('demir', 'house', 'House Demir', '#5ad', true, 0);
  s.tiles[at(8, 5)].owner = 'demir';
  s.tiles[at(8, 5)].building = 'smelter';
  look(s, 'varga');
  return s;
}

describe('fog of war', () => {
  it('a house sees around its land, and farther from its capital', () => {
    const s = fogState();
    expect(sightOf(s, at(5 + LAND.centreSight, 5), 'varga')).toBe('visible');
    expect(sightOf(s, at(5 + LAND.centreSight + 1, 5), 'varga')).toBe('unknown');
    // Land that is not a centre sees less far.
    s.tiles[at(20, 20)].owner = 'varga';
    look(s, 'varga');
    expect(sightOf(s, at(20 + LAND.sight, 20), 'varga')).toBe('visible');
    expect(sightOf(s, at(20 + LAND.sight + 1, 20), 'varga')).toBe('unknown');
  });

  it('remembers what stood on hexes that drop out of sight', () => {
    const s = fogState();
    // The house moves its seat away; the rival razes its smelter, unseen.
    s.tiles[at(5, 5)].owner = null;
    s.tiles[at(30, 20)].owner = 'varga';
    s.factions.varga.capital = at(30, 20);
    s.tiles[at(8, 5)].building = null;
    look(s, 'varga');
    expect(sightOf(s, at(8, 5), 'varga')).toBe('remembered');
    expect(explored(s, at(8, 5), 'varga')).toBe(true);
    const view = fogged(s);
    expect(view.tiles[at(8, 5)].building).toBe('smelter');
    expect(view.tiles[at(8, 5)].owner).toBe('demir');
    expect(view.tiles[at(40, 5)].owner).toBeNull();
  });

  it('hides never-seen ground, deposits included', () => {
    const s = fogState();
    s.tiles[at(40, 25)].rare = 'crystal';
    s.tiles[at(40, 25)].owner = 'demir';
    const t = fogged(s).tiles[at(40, 25)];
    expect(t.rare).toBeUndefined();
    expect(t.owner).toBeNull();
  });

  it('surveys only what a house can see', () => {
    const s = fogState();
    expect(survey(s, at(30, 20))).toEqual({ ok: false, error: 'Out of sight' });
    expect(survey(s, at(6, 5)).ok).toBe(true);
  });

  it('starts each house with its landing in sight and most of the planet unexplored', () => {
    const s = newGame(2);
    for (const f of Object.values(s.factions)) {
      if (f.kind !== 'house') continue;
      expect(sightOf(s, f.capital, f.id)).toBe('visible');
      const known = s.tiles.filter((_, i) => explored(s, i, f.id)).length;
      expect(known).toBeLessThan(s.tiles.length / 4);
    }
    const next = endTurn(s);
    expect(next.factions[next.playerId].explored).toBeDefined();
  });

  it('the Weave feels the whole planet', () => {
    const s = newGame(2, 'weave');
    expect(visible(s, s.playerId)).toBeNull();
    expect(fogged(s)).toBe(s);
  });

  it('names the one planet of the game', () => {
    const s = newGame(5);
    expect(s.planets).toHaveLength(1);
    expect(s.planets[0].name.length).toBeGreaterThan(2);
    expect(newGame(5).planets[0].name).toBe(s.planets[0].name);
  });
});
