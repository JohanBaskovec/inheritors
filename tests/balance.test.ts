import { beforeAll, describe, expect, it } from 'vitest';
import { FACTIONS } from '../src/data/factions';
import { RESOURCES, TRADE_IDS } from '../src/data/resources';
import { newGame } from '../src/sim/mapgen';
import type { GameState } from '../src/sim/state';
import { endTurn } from '../src/sim/turn';

// Guard rails, not exact targets: the computer plays every house, yours
// included, for 100 seasons (25 years) on 12 maps, each with its own drawn
// houses and families, with wars, leavers, courts, the Vael and the Weave.
const SEEDS = [1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12];
const SEASONS = 100;

interface Run {
  seed: number;
  end: GameState;
  houses: string[];
  /** Fewest colonists each house had at any season's end. */
  lowest: Record<string, number>;
  /** Houses that fought a war. */
  warred: Set<string>;
  landBefore: Record<string, number>;
  /** Lowest and highest price of each good over the run, as a share of its base price. */
  low: Record<string, number>;
  high: Record<string, number>;
}

function aiOnly(seed: number): Run {
  let s = newGame(seed);
  s.factions[s.playerId].ai = true;
  const houses = Object.values(s.factions)
    .filter((f) => f.kind === 'house')
    .map((f) => f.id);
  const run: Run = { seed, end: s, houses, lowest: {}, warred: new Set(), landBefore: {}, low: {}, high: {} };
  for (const id of houses) run.landBefore[id] = s.tiles.filter((t) => t.owner === id).length;
  for (let k = 0; k < SEASONS && !s.gameOver; k++) {
    s = endTurn(s);
    for (const w of s.wars) for (const id of [...w.attackers, ...w.defenders]) run.warred.add(id);
    for (const id of houses) run.lowest[id] = Math.min(run.lowest[id] ?? Infinity, s.factions[id].population);
    for (const r of TRADE_IDS) {
      const share = s.market.prices[r]! / RESOURCES[r].market!.basePrice;
      run.low[r] = Math.min(run.low[r] ?? Infinity, share);
      run.high[r] = Math.max(run.high[r] ?? 0, share);
    }
  }
  run.end = s;
  return run;
}

describe('balance: the computer plays every house', () => {
  let runs: Run[] = [];
  beforeAll(() => {
    runs = SEEDS.map(aiOnly);
  }, 240000);

  it('plays the whole span on every map', () => {
    for (const r of runs) {
      expect(r.end.gameOver, `seed ${r.seed}`).toBeNull();
      expect(r.end.turn, `seed ${r.seed}`).toBe(SEASONS);
    }
  });

  it('no house collapses below its starting colonists without a war, and every one grows', () => {
    const start = FACTIONS.house.startingPopulation;
    for (const r of runs) {
      for (const id of r.houses) {
        if (r.warred.has(id)) continue;
        expect(r.lowest[id], `seed ${r.seed} ${id} lowest`).toBeGreaterThanOrEqual(start);
        expect(r.end.factions[id].population, `seed ${r.seed} ${id} at the end`).toBeGreaterThanOrEqual(start * 3);
      }
    }
  });

  it('prices stay within sane bounds', () => {
    for (const r of runs) {
      for (const g of TRADE_IDS) {
        expect(r.low[g], `seed ${r.seed} ${g} low`).toBeGreaterThanOrEqual(0.15);
        expect(r.high[g], `seed ${r.seed} ${g} high`).toBeLessThanOrEqual(5);
      }
      // The goods every house makes still sell for something.
      for (const g of ['ore', 'alloy', 'food', 'water'] as const) {
        expect(r.end.market.prices[g]! / RESOURCES[g].market!.basePrice, `seed ${r.seed} ${g} at the end`).toBeGreaterThanOrEqual(0.3);
      }
    }
  });

  it('land gets claimed: every house spreads by half again, and a good part of the planet is held', () => {
    for (const r of runs) {
      const s = r.end;
      for (const id of r.houses) {
        expect(s.tiles.filter((t) => t.owner === id).length, `seed ${r.seed} ${id}`).toBeGreaterThan(r.landBefore[id] * 1.5);
      }
      const held = s.tiles.filter((t) => t.owner && s.factions[t.owner]?.kind === 'house').length;
      expect(held / s.tiles.length, `seed ${r.seed}`).toBeGreaterThan(0.15);
    }
  });

  it('wars break out on some maps but not all, and no house is gone without a war', () => {
    const withWar = runs.filter((r) => r.warred.size > 0).length;
    expect(withWar, `${withWar} of ${runs.length} maps saw war`).toBeGreaterThanOrEqual(2);
    expect(withWar, `${withWar} of ${runs.length} maps saw war`).toBeLessThanOrEqual(runs.length - 2);
    for (const r of runs) for (const id of r.houses) if (r.end.factions[id].gone) expect(r.warred.has(id), `seed ${r.seed} ${id} gone`).toBe(true);
  });

  it('the gap between the biggest and smallest house stays narrower than before wars and courts', () => {
    const gap = (r: Run) => {
      const pops = r.houses.filter((id) => !r.end.factions[id].gone).map((id) => r.end.factions[id].population);
      return Math.max(...pops) / Math.max(1, Math.min(...pops));
    };
    const gaps = runs.map(gap).sort((a, b) => a - b);
    expect(gaps[Math.floor(gaps.length / 2)], `median gap, all ${gaps.map((g) => g.toFixed(1)).join(' ')}`).toBeLessThan(4.5);
    // Where no war was fought, no house falls too far behind.
    for (const r of runs) if (!r.warred.size) expect(gap(r), `seed ${r.seed}`).toBeLessThan(6.5);
  });

  it('your house, played by the same planner, keeps pace with the rivals', () => {
    const mean = (xs: number[]) => xs.reduce((a, b) => a + b, 0) / xs.length;
    const yours = mean(runs.map((r) => r.end.factions[r.end.playerId].population));
    const theirs = mean(runs.flatMap((r) => r.houses.filter((id) => id !== r.end.playerId).map((id) => r.end.factions[id].population)));
    expect(yours, `yours ${yours}, theirs ${theirs}`).toBeGreaterThan(theirs * 0.75);
  });
});
