import { holdings as holdingsOf } from '../src/sim/factions';
import { rival } from '../src/sim/rivals';
import { player } from '../src/sim/factions';
import { describe, expect, test } from 'vitest';
import { WEAVE_PLAY as W } from '../src/data/weavePlay';
import { distance, neighbors, toCoord } from '../src/sim/hex';
import { newGame } from '../src/sim/mapgen';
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
      expect(player(s).headId).toBeNull();
      const heart = s.mystery.heart!;
      expect(s.tiles[heart].building).toBe('heart');
      expect(s.tiles[heart].terrain).toBe('forest');
      expect(liveHouses(s).length).toBe(4);
      expect(player(s).credits).toBe(W.startBiomass);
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
    expect(player(next).credits).toBe(player(s).credits + got.biomass);
    expect(next.weaveLog!.length).toBe(3);
  });

  test('the forest grows into open plains it touches, and organs grow in it', () => {
    const s = newGame(2, 'weave');
    const plain = s.tiles.findIndex((t, i) => canGrow(s, i) === null && t.terrain === 'plains');
    const g = ok(grow(s, plain));
    expect(g.tiles[plain].terrain).toBe('forest');
    expect(player(g).credits).toBe(player(s).credits - W.growCost);
    const far = s.tiles.findIndex((t, i) => t.terrain === 'plains' && !neighbors(i, s.width, s.height).some((n) => s.tiles[n].terrain === 'forest'));
    expect(canGrow(s, far)).toMatch(/touch/);
    const spot = [...core(s)].find((i) => canGrowOrgan(s, i, 'digester') === null)!;
    const d = ok(growOrgan(s, spot, 'digester'));
    expect(income(d).biomass).toBe(income(s).biomass + W.biomassPerDigester);
  });

  test('dens near the heart defend it, and dens near a holding overgrow it', () => {
    let s = newGame(3, 'weave');
    player(s).credits = 2000;
    const heart = s.mystery.heart!;
    const before = heartDefence(s);
    const by = neighbors(heart, s.width, s.height).find((i) => canGrowOrgan(s, i, 'den') === null)!;
    s = ok(growOrgan(s, by, 'den'));
    expect(heartDefence(s)).toBe(before + W.denStrength);
    // A holding at the edge of its house's land, with forest grown beside it.
    const free = (n: number) => !s.tiles[n].building && !s.tiles[n].road && s.mystery.heart !== n;
    const [id, h] = liveHouses(s)
      .flatMap(([hid]) => holdingsOf(s, hid).map((x) => [hid, x] as const))
      .find(([, x]) => x.kind !== 'hall' && neighbors(x.index, s.width, s.height).some(free))!;
    const edge = neighbors(h.index, s.width, s.height).find(free)!;
    s.tiles[edge].terrain = 'forest';
    s.tiles[edge].owner = null;
    const weak = overgrowOdds(s, h.index);
    s = ok(growOrgan(s, edge, 'den'));
    expect(overgrowOdds(s, h.index)).toBeGreaterThan(weak);
    rival(s, id)!.army.troops = 0;
    s = ok(overgrow(s, h.index));
    expect(s.tiles[h.index].owner).toBeNull();
    expect(s.tiles[h.index].terrain).toBe('forest');
    expect(holdingsOf(s, id).some((x) => x.index === h.index)).toBe(false);
  });

  test('storms frighten, whispers win trust, and trust earns a pact', () => {
    let s = newGame(4, 'weave');
    player(s).influence = 60;
    const [id] = liveHouses(s)[0];
    s = ok(storm(s, id));
    expect(rival(s, id)!.fear).toBe(W.stormFear);
    expect(offerPact(s, id).ok).toBe(false);
    for (let k = 0; k < 7; k++) s = ok(whisper(s, id));
    s = ok(offerPact(s, id));
    expect(rival(s, id)!.pact).toBe(true);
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
