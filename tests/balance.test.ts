import { player } from '../src/sim/factions';
import { describe, expect, it } from 'vitest';
import { CONFIG } from '../src/data/config';
import { newGame } from '../src/sim/mapgen';
import { playBot } from './bot';

// Guard rails, not exact targets: a naive player who never automates should
// land around the credits goal. If a balance change trips this, check whether
// the game got much harder or much easier on purpose, then adjust.
describe('balance', () => {
  it('a naive greedy player lands around the credits goal', () => {
    const results = [];
    for (let seed = 1; seed <= 12; seed++) {
      const end = playBot(seed, CONFIG.goalSeasons, newGame(seed));
      results.push({ seed, credits: player(end).credits, pop: player(end).population, mood: player(end).mood, goal: end.goalReachedTurn });
    }
    const reached = results.filter((r) => r.goal !== null);
    const average = results.reduce((sum, r) => sum + r.credits, 0) / results.length;
    // 5, not 6, since land claims (6.3) made growing cost a little more; the goal goes in 6.6.
    expect(reached.length, JSON.stringify(results)).toBeGreaterThanOrEqual(5);
    expect(average).toBeGreaterThan(4500);
    for (const r of reached) expect(r.goal!).toBeGreaterThan(20);
    // No colony collapses below its starting size.
    for (const r of results) expect(r.pop).toBeGreaterThanOrEqual(8);
  });
});
