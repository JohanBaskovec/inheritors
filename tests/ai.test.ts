import { describe, expect, test } from 'vitest';
import { FACTIONS } from '../src/data/factions';
import { aiTurn, decide } from '../src/sim/ai';
import { holdings, homeGroundOf, player, rivalHouses } from '../src/sim/factions';
import { canBuild, canBuildRoad } from '../src/sim/actions';
import { neighbors } from '../src/sim/hex';
import { forecast } from '../src/sim/forecast';
import { newGame } from '../src/sim/mapgen';
import { endTurn } from '../src/sim/turn';
import { playBot } from './bot';

describe('rival houses play the real economy', () => {
  test('each house lands like you: a hall, the same first buildings, colonists, credits and food', () => {
    const s = newGame(6);
    const rules = FACTIONS.house;
    for (const r of rivalHouses(s)) {
      const held = holdings(s, r.id);
      expect(held[0]).toEqual({ index: r.capital, kind: 'hall' });
      for (const b of rules.startingBuildings) expect(held.some((h) => h.kind === b)).toBe(true);
      expect(r.population).toBe(rules.startingPopulation);
      expect(r.credits).toBe(rules.startingCredits);
      expect(s.tiles[r.capital].stock.food).toBe(rules.startingStock.food);
      expect(r.ai).toBe(true);
    }
    expect(player(s).ai).toBe(false);
  });

  test('over ten years every house grows its colony and earns', () => {
    for (const seed of [1, 2, 3, 4, 5, 6]) {
      const s = playBot(seed, 40, newGame(seed));
      for (const r of rivalHouses(s)) {
        const why = `${r.id} on seed ${seed}`;
        expect(r.population, why).toBeGreaterThan(FACTIONS.house.startingPopulation);
        expect(holdings(s, r.id).length, why).toBeGreaterThanOrEqual(10);
        expect(r.credits, why).toBeGreaterThan(0);
        expect(r.lastReport!.produced.alloy ?? r.lastReport!.produced.food ?? 0, why).toBeGreaterThan(0);
      }
    }
  });

  test('a house builds only on free land and with its own credits', () => {
    const s = newGame(3);
    const after = aiTurn(s, 'okafor');
    for (let i = 0; i < s.tiles.length; i++) {
      const [a, b] = [s.tiles[i], after.tiles[i]];
      if (a.building === b.building && a.road === b.road) continue;
      expect(a.owner).toBeNull();
      expect(b.owner).toBe('okafor');
    }
    expect(after.factions.okafor.credits).toBeLessThan(s.factions.okafor.credits);
    expect(after.factions.okafor.credits).toBeGreaterThanOrEqual(0);
    expect(player(after)).toEqual(player(s));
  });

  test("no one builds on another house's home ground", () => {
    const s = newGame(3);
    const seat = s.factions.okafor.capital;
    const near = neighbors(seat, s.width, s.height).find((i) => !s.tiles[i].building)!;
    expect(canBuild(s, near, 'generator')).toMatch(/Home ground of House Okafor/);
    expect(canBuildRoad(s, near)).toMatch(/Home ground/);
    expect(canBuild(s, near, 'generator', 'okafor')).toBeNull();
    const after = playBot(3, 20, s);
    for (const r of rivalHouses(after)) {
      for (const h of holdings(after, r.id)) expect(homeGroundOf(after, h.index, r.id)).toBeUndefined();
    }
  });

  test('its first moves fix power and trade before growing', () => {
    const s = newGame(3);
    expect(decide(s, 'okafor')).toBe('depot');
    expect(decide(s, 'lindqvist')).toBe('depot');
  });

  test("the houses' moves don't change your forecast", () => {
    let s = newGame(2);
    for (let k = 0; k < 12; k++) {
      const f = forecast(s);
      const next = endTurn(s);
      expect(player(next).lastReport!.produced).toEqual(f.produced);
      s = next;
    }
  });

  test('the houses play the same way every time', () => {
    const a = playBot(5, 20, newGame(5));
    const b = playBot(5, 20, newGame(5));
    expect(a.factions).toEqual(b.factions);
    expect(a.tiles).toEqual(b.tiles);
  });
});
