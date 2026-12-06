import { describe, expect, test } from 'vitest';
import { CLANS } from '../src/data/clans';
import { build, canBuild, canBuildRoad } from '../src/sim/actions';
import {
  ally,
  canAlly,
  canDisplace,
  clanAt,
  clanSeason,
  displace,
  gift,
  hire,
  hiredWorkers,
  livingClans,
  newClans,
  setProtected,
  setTrade,
} from '../src/sim/clans';
import { distance, neighbors, toCoord } from '../src/sim/hex';
import { newGame } from '../src/sim/mapgen';
import { createRng } from '../src/sim/rng';
import { migrate } from '../src/save/migrate';
import { exposureGain } from '../src/sim/spores';
import type { GameState } from '../src/sim/state';
import { endTurn } from '../src/sim/turn';
import { canClear, clearForest } from '../src/sim/weave';
import { fieldStrength } from '../src/sim/war';
import { apply, at, blankState } from './helpers';

/** A blank map with one village in a ring of forest at (6, 6). */
function withVillage(opinion = 0): GameState {
  const s = blankState();
  const v = at(6, 6);
  s.tiles[v].terrain = 'forest';
  for (const n of neighbors(v, s.width, s.height)) s.tiles[n].terrain = 'forest';
  s.weave.initialForests = 7;
  newClans(s, createRng(1));
  s.clans = s.clans.slice(0, 1);
  s.clans[0].village = v;
  s.clans[0].opinion = opinion;
  return s;
}

describe('native clans', () => {
  test('villages stand deep in the forest, away from the landing site and each other', () => {
    for (let seed = 1; seed <= 12; seed++) {
      const s = newGame(seed);
      expect(s.clans.length).toBeGreaterThan(0);
      expect(s.clans.length).toBeLessThanOrEqual(CLANS.count);
      const land = toCoord(s.landingSite, s.width);
      for (const c of s.clans) {
        expect(s.tiles[c.village].terrain).toBe('forest');
        expect(distance(land, toCoord(c.village, s.width))).toBeGreaterThanOrEqual(CLANS.clearOfLanding);
        for (const o of s.clans) if (o !== c) expect(distance(toCoord(o.village, s.width), toCoord(c.village, s.width))).toBeGreaterThanOrEqual(CLANS.apart);
      }
    }
  });

  test('nothing is built or cleared on a village; protection guards the land around it', () => {
    const s = withVillage();
    const v = s.clans[0].village;
    expect(clanAt(s, v)?.id).toBe(s.clans[0].id);
    expect(canBuild(s, v, 'harvester')).toMatch(/village/);
    expect(canClear(s, v, false)).toMatch(/village/);
    const n = neighbors(v, s.width, s.height)[0];
    expect(canBuild(s, n, 'harvester')).toBeNull();
    const p = apply(s, (x) => setProtected(x, x.clans[0].id, true));
    expect(p.clans[0].opinion).toBe(CLANS.protectOpinion);
    expect(canBuild(p, n, 'harvester')).toMatch(/Protected/);
    expect(canClear(p, n, false)).toMatch(/Protected/);
    expect(canBuildRoad(p, n)).toMatch(/Protected/);
    expect(p.houses.lindqvist.opinion).toBeGreaterThan(s.houses.lindqvist.opinion);
  });

  test('clearing the forest angers them, most of all near the village', () => {
    const s = withVillage();
    const near = neighbors(s.clans[0].village, s.width, s.height)[0];
    expect(apply(s, (x) => clearForest(x, near, false)).clans[0].opinion).toBe(-CLANS.clearNear);
    s.tiles[at(1, 1)].terrain = 'forest';
    expect(apply(s, (x) => clearForest(x, at(1, 1), false)).clans[0].opinion).toBe(-CLANS.clearAnywhere);
  });

  test('gifts warm them, once a season', () => {
    const s = withVillage();
    const g = apply(s, (x) => gift(x, x.clans[0].id));
    expect(g.clans[0].opinion).toBe(CLANS.giftOpinion);
    expect(gift(g, g.clans[0].id).ok).toBe(false);
  });

  test('trade brings biomass and medicine for credits', () => {
    const s = apply(withVillage(5), (x) => build(x, at(2, 2), 'generator'), (x) => setTrade(x, x.clans[0].id, true));
    s.landingSite = at(2, 2);
    const before = s.credits;
    const news = clanSeason(s);
    expect(news).toEqual([]);
    expect(s.credits).toBeLessThan(before);
    expect(s.tiles[at(2, 2)].stock.biomass).toBe(CLANS.tradeBiomass);
    expect(s.tiles[at(2, 2)].stock.medicine).toBe(CLANS.tradeMedicine);
    expect(setTrade(withVillage(-5), 'clan1', true).ok).toBe(false);
  });

  test('hired Vael crew buildings, spare colonists the spores, and leave unhappy employers', () => {
    let s = withVillage(CLANS.hireMin);
    s.population = 0;
    s = apply(s, (x) => build(x, at(6, 7), 'harvester'));
    expect(exposureGain(s)).toBe(CLANS.sporesPerHired * 0 + 1.5);
    const idle = endTurn(s);
    expect(idle.status[at(6, 7)].running).toBe(false);
    s = apply(s, (x) => hire(x, x.clans[0].id, 1));
    expect(hiredWorkers(s)).toBe(1);
    expect(exposureGain(s)).toBe(0.5);
    const worked = endTurn(s);
    expect(worked.status[at(6, 7)].running).toBe(true);
    expect(hire(s, s.clans[0].id, 99).ok).toBe(false);
    s.clans[0].opinion = -5;
    clanSeason(s);
    expect(s.clans[0].hired).toBe(0);
  });

  test('an alliance needs a Touched voice and close friendship, and adds to the army', () => {
    const s = withVillage(CLANS.allyMin);
    expect(canAlly(s, s.clans[0])).toMatch(/Touched/);
    s.characters.push({ ...structuredClone(newGame(1).characters[0]), id: 1, traits: ['touched'] });
    s.headId = 1;
    expect(canAlly(s, s.clans[0])).toBeNull();
    const a = apply(s, (x) => ally(x, x.clans[0].id));
    expect(fieldStrength(a)).toBeGreaterThan(fieldStrength(s));
    a.clans[0].opinion = CLANS.allyKeep - 1;
    clanSeason(a);
    expect(a.clans[0].allied).toBe(false);
  });

  test('driving a clan out takes troops, wounds the Weave and turns the others', () => {
    const s = newGame(2);
    expect(canDisplace(s, s.clans[0])).toMatch(/troops/);
    s.army.troops = CLANS.displaceTroops;
    const d = apply(s, (x) => displace(x, x.clans[0].id));
    expect(d.clans[0].gone).toBe(true);
    expect(livingClans(d).length).toBe(s.clans.length - 1);
    expect(d.tiles[s.clans[0].village].terrain).toBe('plains');
    expect(d.weave.attitude).toBe(-CLANS.displaceWeave);
    expect(d.weave.memory).toBe(CLANS.displaceWeave);
    for (const c of livingClans(d)) expect(c.opinion).toBe(-CLANS.displaceOthers);
    expect(clanAt(d, s.clans[0].village)).toBeUndefined();
  });
});

test('a version 9 save gains native clans', () => {
  const v9 = structuredClone(newGame(4)) as Partial<GameState> & { version: number };
  v9.version = 9;
  delete v9.clans;
  const m = migrate(v9)!;
  expect(m.version).toBe(11);
  expect(m.clans.length).toBeGreaterThan(0);
});
