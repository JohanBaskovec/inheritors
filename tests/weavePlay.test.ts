import { describe, expect, test } from 'vitest';
import { WEAVE_PLAY as W } from '../src/data/weavePlay';
import { distance, neighbors, toCoord } from '../src/sim/hex';
import { newGame } from '../src/sim/mapgen';
import { migrate } from '../src/save/migrate';
import type { GameState } from '../src/sim/state';
import {
  canGrow,
  canGrowOrgan,
  core,
  endWeaveTurn,
  grow,
  growOrgan,
  heartDefence,
  income,
  isWeave,
  liveHouses,
  lobes,
  offerPact,
  overgrow,
  overgrowOdds,
  storm,
  whisper,
} from '../src/sim/weavePlay';
import { playWeave } from './weaveBot';

const ok = (r: { ok: boolean; state?: GameState; error?: string }) => {
  if (!r.ok || !r.state) throw new Error(r.error);
  return r.state;
};

describe('playing the Weave', () => {
  test('a Weave campaign starts with a heart deep in the forest and the newcomers on the plains', () => {
    for (let seed = 1; seed <= 8; seed++) {
      const s = newGame(seed, 'weave');
      expect(isWeave(s)).toBe(true);
      expect(s.headId).toBeNull();
      const heart = s.mystery.heart!;
      expect(s.tiles[heart].building).toBe('heart');
      expect(s.tiles[heart].terrain).toBe('forest');
      expect(liveHouses(s).length).toBe(4);
      expect(s.credits).toBe(W.startBiomass);
      expect(s.weave.initialForests).toBeGreaterThan(newGame(seed).weave.initialForests);
      expect(core(s).has(heart)).toBe(true);
    }
  });

  test('a year brings biomass from the forest joined to the heart, and spores', () => {
    const s = newGame(2, 'weave');
    const got = income(s);
    expect(got.biomass).toBeGreaterThan(0);
    const next = endWeaveTurn(s);
    expect(next.turn).toBe(4);
    expect(next.credits).toBe(s.credits + got.biomass);
    expect(next.weaveLog!.length).toBe(3);
  });

  test('the forest grows into open plains it touches, and organs grow in it', () => {
    const s = newGame(2, 'weave');
    const plain = s.tiles.findIndex((t, i) => canGrow(s, i) === null && t.terrain === 'plains');
    const g = ok(grow(s, plain));
    expect(g.tiles[plain].terrain).toBe('forest');
    expect(g.credits).toBe(s.credits - W.growCost);
    const far = s.tiles.findIndex((t, i) => t.terrain === 'plains' && !neighbors(i, s.width, s.height).some((n) => s.tiles[n].terrain === 'forest'));
    expect(canGrow(s, far)).toMatch(/touch/);
    const spot = [...core(s)].find((i) => canGrowOrgan(s, i, 'digester') === null)!;
    const d = ok(growOrgan(s, spot, 'digester'));
    expect(income(d).biomass).toBe(income(s).biomass + W.biomassPerDigester);
  });

  test('dens near the heart defend it, and dens near a holding overgrow it', () => {
    let s = newGame(3, 'weave');
    s.credits = 2000;
    const heart = s.mystery.heart!;
    const before = heartDefence(s);
    const by = neighbors(heart, s.width, s.height).find((i) => canGrowOrgan(s, i, 'den') === null)!;
    s = ok(growOrgan(s, by, 'den'));
    expect(heartDefence(s)).toBe(before + W.denStrength);
    // A holding at the forest's edge.
    const [id, r] = liveHouses(s)[0];
    const h = r.holdings.find((x) => x.kind !== 'hall')!;
    const edge = neighbors(h.index, s.width, s.height).find((n) => !s.tiles[n].owner && !s.tiles[n].building)!;
    s.tiles[edge].terrain = 'forest';
    const weak = overgrowOdds(s, h.index);
    s = ok(growOrgan(s, edge, 'den'));
    expect(overgrowOdds(s, h.index)).toBeGreaterThan(weak);
    s.rivals[id].troops = 0;
    s = ok(overgrow(s, h.index));
    expect(s.tiles[h.index].owner).toBeNull();
    expect(s.tiles[h.index].terrain).toBe('forest');
    expect(s.rivals[id].holdings.some((x) => x.index === h.index)).toBe(false);
  });

  test('storms frighten, whispers win trust, and trust earns a pact', () => {
    let s = newGame(4, 'weave');
    s.influence = 60;
    const [id] = liveHouses(s)[0];
    s = ok(storm(s, id));
    expect(s.rivals[id].fear).toBe(W.stormFear);
    expect(offerPact(s, id).ok).toBe(false);
    for (let k = 0; k < 7; k++) s = ok(whisper(s, id));
    s = ok(offerPact(s, id));
    expect(s.rivals[id].pact).toBe(true);
  });

  test('forest cut off from the heart forms lobes, which may break away', () => {
    const s = newGame(5, 'weave');
    const heart = s.mystery.heart!;
    // A small island of forest far from the heart.
    const far = s.tiles.findIndex((t, i) => t.terrain === 'plains' && !t.owner && distance(toCoord(i, s.width), toCoord(heart, s.width)) > 8 && neighbors(i, s.width, s.height).every((n) => s.tiles[n].terrain !== 'forest'));
    s.tiles[far].terrain = 'forest';
    expect(lobes(s).some((g) => g.includes(far))).toBe(true);
    expect(core(s).has(far)).toBe(false);
  });

  test('a version 12 save gains the Weave campaign fields', () => {
    const v12 = structuredClone(newGame(4)) as Partial<GameState> & { version: number };
    v12.version = 12;
    delete v12.wild;
    delete v12.threat;
    delete v12.weaveLog;
    const m = migrate(v12)!;
    expect(m.version).toBe(13);
    expect(m.wild).toEqual([]);
    expect(m.threat).toBeNull();
  });
});

describe('Weave balance', () => {
  test('a Weave that does nothing is overrun, and one that plays answers the newcomers', () => {
    let passiveWins = 0;
    let activeWins = 0;
    let activeLosses = 0;
    for (let seed = 1; seed <= 12; seed++) {
      if (playWeave(newGame(seed, 'weave'), false).goalReachedTurn !== null) passiveWins++;
      const g = playWeave(newGame(seed, 'weave'), true);
      if (g.goalReachedTurn !== null) activeWins++;
      if (g.gameOver) activeLosses++;
    }
    expect(passiveWins).toBeLessThanOrEqual(3);
    expect(activeWins).toBeGreaterThanOrEqual(6);
    expect(activeLosses).toBeLessThanOrEqual(3);
  }, 60000);
});
