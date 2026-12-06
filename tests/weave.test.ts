import { describe, expect, test } from 'vitest';
import { EVENTS } from '../src/data/events';
import { WEAVE } from '../src/data/weave';
import { build, canBuild, canBuildRoad } from '../src/sim/actions';
import { queueEvent, resolveEvent } from '../src/sim/events';
import { distance, neighbors, toCoord } from '../src/sim/hex';
import { newGame } from '../src/sim/mapgen';
import { createRng } from '../src/sim/rng';
import { migrate } from '../src/save/migrate';
import type { GameState } from '../src/sim/state';
import { endTurn } from '../src/sim/turn';
import { clearForest, forestCount, forestNeighbours, weaveHealth, weaveSeason } from '../src/sim/weave';
import { apply, at, blankState } from './helpers';

const forestAt = (s: GameState) => s.tiles.findIndex((t) => t.terrain === 'forest');

describe('the Weave', () => {
  test('its forests grow away from the landing site', () => {
    for (let seed = 1; seed <= 15; seed++) {
      const s = newGame(seed);
      expect(forestCount(s)).toBeGreaterThan(0);
      expect(s.weave.initialForests).toBe(forestCount(s));
      const land = toCoord(s.landingSite, s.width);
      s.tiles.forEach((t, i) => {
        if (t.terrain === 'forest') expect(distance(land, toCoord(i, s.width))).toBeGreaterThanOrEqual(WEAVE.forestClearOfLanding);
      });
      expect(weaveHealth(s)).toBe(100);
    }
  });

  test('clearing hurts it; burning hurts more, and both are remembered', () => {
    const s = newGame(3);
    s.credits = 500;
    const i = forestAt(s);
    const cleared = clearForest(s, i, false);
    const burned = clearForest(s, i, true);
    if (!cleared.ok || !burned.ok) throw new Error('clear failed');
    expect(cleared.state.tiles[i].terrain).toBe('plains');
    expect(cleared.state.weave.attitude).toBe(-WEAVE.clearHarm);
    expect(burned.state.weave.attitude).toBe(-WEAVE.burnHarm);
    expect(burned.state.weave.memory).toBe(WEAVE.burnHarm);
    expect(burned.state.credits).toBe(500 - WEAVE.burnCost);
    expect(weaveHealth(burned.state)).toBeLessThan(100);
  });

  test('only harvesters stand in the forest, and roads need it cleared', () => {
    const s = blankState();
    s.tiles[at(4, 4)].terrain = 'forest';
    expect(canBuild(s, at(4, 4), 'smelter')).toMatch(/Needs/);
    expect(canBuild(s, at(4, 4), 'harvester')).toBeNull();
    expect(canBuildRoad(s, at(4, 4))).toMatch(/Clear/);
  });

  test('left alone it calms, up to a point; pollution and its edge anger it', () => {
    const s = blankState();
    for (let k = 0; k < 100; k++) weaveSeason(s, 0, createRng(k));
    expect(s.weave.attitude).toBe(WEAVE.calmCap);
    const angry = blankState();
    weaveSeason(angry, 20, createRng(1));
    expect(angry.weave.attitude).toBeLessThan(0);
    const edge = apply(blankState(), (x) => build(x, at(3, 3), 'smelter'));
    edge.tiles[at(4, 3)].terrain = 'forest';
    expect(forestNeighbours(edge)).toEqual([at(3, 3)]);
  });

  test('harvesters stop when the Weave withholds its growth', () => {
    const s = apply(blankState({ population: 5 }), (x) => {
      x.tiles[at(4, 4)].terrain = 'forest';
      return build(x, at(4, 4), 'harvester');
    });
    const fine = endTurn(s);
    expect(fine.lastReport!.produced.biomass).toBe(3);
    s.weave.attitude = WEAVE.harvestMin - 5;
    const idle = endTurn(s);
    expect(idle.lastReport!.produced.biomass ?? 0).toBe(0);
    expect(idle.status[at(4, 4)].reason).toMatch(/withholds/);
  });

  test('a healthy forest creeps into empty land', () => {
    const s = blankState();
    s.tiles[at(6, 6)].terrain = 'forest';
    s.weave.initialForests = 1;
    weaveSeason(s, 0, () => 0);
    expect(forestCount(s)).toBe(2);
  });

  test('when hostile, it can destroy a building at its edge', () => {
    let s = apply(blankState(), (x) => build(x, at(3, 3), 'smelter'));
    s.tiles[at(4, 3)].terrain = 'forest';
    s.weave.attitude = -40;
    const ctx = EVENTS.toxic_bloom.pick!(s, () => 0)!;
    expect(ctx.index).toBe(at(3, 3));
    const card = queueEvent(s, 'toxic_bloom', ctx, createRng(1));
    const r = resolveEvent(s, card.id, 1);
    if (!r.ok) throw new Error(r.error);
    s = r.state;
    expect(s.tiles[at(3, 3)].building).toBeNull();
    expect(neighbors(at(3, 3), s.width, s.height).some((n) => s.tiles[n].terrain === 'forest')).toBe(true);
  });
});

test('a phase 3 save gains forests and the new goods', () => {
  const v7 = structuredClone(newGame(6)) as Partial<GameState> & { version: number };
  v7.version = 7;
  for (const t of v7.tiles!) if (t.terrain === 'forest') t.terrain = 'plains';
  delete v7.weave;
  delete v7.market!.prices.biomass;
  const m = migrate(v7)!;
  expect(m.version).toBe(11);
  expect(forestCount(m)).toBeGreaterThan(0);
  expect(m.market.prices.biomass).toBeGreaterThan(0);
  expect(m.market.orders.medicine!.mode).toBe('hold');
});
