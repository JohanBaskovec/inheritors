import { player } from '../src/sim/factions';
import { describe, expect, it } from 'vitest';
import { CONFIG } from '../src/data/config';
import { FACTIONS } from '../src/data/factions';
import { newGame } from '../src/sim/mapgen';
import { playBot } from './bot';

// Guard rails, not exact targets. Since the rival houses play the real
// economy on the big map (6.2 to 6.4), they flood the alloy market and a naive
// player who never automates rarely reaches the old credits goal, which goes
// in 6.6. Until the AI-only balance checks of 6.7, this guards against
// collapse: no colony shrinks below its starting colonists or goes broke, and
// on average they end well off. Since 6.5 the rivals sell on the same market,
// a unit at a time, and alloy settles near their floor of about 20 credits.
describe('balance', () => {
  it('a naive greedy player neither collapses nor goes broke', () => {
    const results = [];
    for (let seed = 1; seed <= 12; seed++) {
      const end = playBot(seed, CONFIG.goalSeasons, newGame(seed));
      results.push({ seed, credits: player(end).credits, pop: player(end).population, mood: player(end).mood, goal: end.goalReachedTurn });
    }
    const average = results.reduce((sum, r) => sum + r.credits, 0) / results.length;
    expect(average, JSON.stringify(results)).toBeGreaterThan(2000);
    for (const r of results) {
      expect(r.credits, `seed ${r.seed}`).toBeGreaterThan(0);
      // No colony collapses below its starting size.
      expect(r.pop, `seed ${r.seed}`).toBeGreaterThanOrEqual(FACTIONS.house.startingPopulation);
    }
  });
});
