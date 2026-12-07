import { describe, expect, test } from 'vitest';
import { LAND } from '../src/data/land';
import { build, buildPrice, buildCost, buildRoad, canBuild, canBuildRoad, canClaim, claim, demolish } from '../src/sim/actions';
import { player, rivalHouses } from '../src/sim/factions';
import { distance, neighbors, toCoord } from '../src/sim/hex';
import { centreDistance, claimPrice } from '../src/sim/land';
import { newGame } from '../src/sim/mapgen';
import type { GameState } from '../src/sim/state';
import { canGrow, grow } from '../src/sim/weavePlay';
import { apply, at, blankState } from './helpers';
import { playBot } from './bot';

const owned = (s: GameState, fid: string) => s.tiles.flatMap((t, i) => (t.owner === fid ? [i] : []));

/** A blank map where you hold only the hexes around (3, 3). */
function smallClaim(): GameState {
  const s = blankState();
  for (const t of s.tiles) t.owner = null;
  player(s).capital = at(3, 3);
  for (const i of [at(3, 3), ...neighbors(at(3, 3), s.width, s.height)]) s.tiles[i].owner = s.playerId;
  return s;
}

describe('land claims', () => {
  test('every house starts with the open land around its landing site', () => {
    const s = newGame(4);
    for (const f of [player(s), ...rivalHouses(s)]) {
      const seat = toCoord(f.capital, s.width);
      for (const i of owned(s, f.id)) expect(distance(seat, toCoord(i, s.width))).toBeLessThanOrEqual(LAND.startRadius);
      for (const i of owned(s, f.id)) expect(s.tiles[i].terrain).not.toBe('forest');
      expect(owned(s, f.id).length).toBeGreaterThan(6);
    }
  });

  test("no one builds on another house's land", () => {
    const s = newGame(3);
    const theirs = owned(s, 'okafor').find((i) => !s.tiles[i].building && s.tiles[i].terrain === 'plains')!;
    expect(canBuild(s, theirs, 'generator')).toMatch(/Held by House Okafor/);
    expect(canBuildRoad(s, theirs)).toMatch(/Held by/);
    expect(canClaim(s, theirs)).toMatch(/Held by/);
    expect(canBuild(s, theirs, 'generator', 'okafor')).toBeNull();
    const mine = owned(s, s.playerId).find((i) => !s.tiles[i].building && s.tiles[i].terrain === 'plains')!;
    expect(canBuild(s, mine, 'generator', 'okafor')).toMatch(/Held by House Varga/);
  });

  test('a claim must touch your land, and building on open land claims it', () => {
    const s = smallClaim();
    expect(canBuild(s, at(8, 8), 'generator')).toMatch(/touch your land/);
    expect(canClaim(s, at(8, 8))).toMatch(/touch your land/);
    const edge = at(5, 3);
    expect(s.tiles[edge].owner).toBeNull();
    expect(buildPrice(s, edge, 'generator')).toBe(buildCost(s, 'generator') + claimPrice(s, edge, s.playerId));
    const after = apply(s, (x) => build(x, edge, 'generator'));
    expect(after.tiles[edge].owner).toBe(s.playerId);
    expect(player(after).credits).toBe(player(s).credits - buildPrice(s, edge, 'generator'));
    // A road claims its hex too, so a line of roads reaches out one hex at a time.
    const road = apply(after, (x) => buildRoad(x, at(6, 3)));
    expect(road.tiles[at(6, 3)].owner).toBe(s.playerId);
  });

  test('claims cost more the farther they are from your capital, until an outpost', () => {
    const s = smallClaim();
    expect(claimPrice(s, at(5, 3), s.playerId)).toBe(LAND.claimBase + 2 * LAND.claimPerHex);
    let x = s;
    for (let col = 5; col <= 10; col++) x = apply(x, (y) => claim(y, at(col, 3)));
    const far = at(11, 3);
    expect(centreDistance(x, far, x.playerId)).toBe(8);
    const before = claimPrice(x, far, x.playerId);
    x = apply(x, (y) => build(y, at(10, 3), 'outpost'));
    expect(claimPrice(x, far, x.playerId)).toBe(LAND.claimBase + LAND.claimPerHex);
    expect(claimPrice(x, far, x.playerId)).toBeLessThan(before);
  });

  test('your land stays yours when you tear down what stands on it', () => {
    const s = smallClaim();
    const built = apply(s, (x) => build(x, at(4, 3), 'generator'));
    const gone = apply(built, (x) => demolish(x, at(4, 3)));
    expect(gone.tiles[at(4, 3)].owner).toBe(s.playerId);
  });

  test("claiming the Weave's forest angers it", () => {
    const s = smallClaim();
    s.tiles[at(5, 3)].terrain = 'forest';
    const after = apply(s, (x) => claim(x, at(5, 3)));
    expect(after.weave.attitude).toBe(s.weave.attitude - LAND.forestHarm);
  });

  test('the rival houses claim land as they grow', () => {
    const s = newGame(2);
    const after = playBot(2, 24, s);
    for (const r of rivalHouses(after)) {
      expect(owned(after, r.id).length, r.id).toBeGreaterThan(owned(s, r.id).length);
      // Every hex it holds joins its land: it never claims an island.
      const land = new Set(owned(after, r.id));
      const seen = new Set([r.capital]);
      const queue = [r.capital];
      for (let q = 0; q < queue.length; q++)
        for (const n of neighbors(queue[q], after.width, after.height))
          if (land.has(n) && !seen.has(n)) {
            seen.add(n);
            queue.push(n);
          }
      expect(seen.size, r.id).toBe(land.size);
    }
  });
});

describe('land in the Weave campaign', () => {
  test("the Weave can take back a house's empty land, but not what stands on it", () => {
    let tried = false;
    for (let seed = 1; seed <= 8 && !tried; seed++) {
      const s = newGame(seed, 'weave');
      player(s).credits = 1000;
      for (const house of rivalHouses(s)) {
        const empty = owned(s, house.id).find((i) => !s.tiles[i].building && !s.tiles[i].road && s.tiles[i].terrain === 'plains');
        const edge = empty === undefined ? undefined : neighbors(empty, s.width, s.height).find((n) => s.tiles[n].owner === null && !s.tiles[n].building);
        if (empty === undefined || edge === undefined) continue;
        s.tiles[edge].terrain = 'forest';
        expect(canGrow(s, empty)).toBeNull();
        const after = apply(s, (x) => grow(x, empty));
        expect(after.tiles[empty].owner).toBeNull();
        expect(after.tiles[empty].terrain).toBe('forest');
        expect(canGrow(s, house.capital)).toMatch(/Held by|open plains/);
        tried = true;
        break;
      }
    }
    expect(tried).toBe(true);
  });
});
