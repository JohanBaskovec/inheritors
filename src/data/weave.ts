// The Weave: the planet's single living mind. Starting points to tune.

export const WEAVE = {
  /** Map generation: noise above this on plains becomes forest, kept away from the landing site. */
  forestThreshold: 0.63,
  forestClearOfLanding: 3,

  /** Attitude toward you runs from −100 to 100. Each season it drifts up this much... */
  calm: 0.8,
  /** ...but no higher than this from calm alone. Pacts and kinship go further. */
  calmCap: 40,
  /** Harm per season: per point of pollution, and per building next to its forest. */
  harmPerPollution: 0.15,
  harmPerNeighbour: 0.25,
  /** Buildings that don't hurt it when they stand next to the forest. */
  gentle: ['harvester', 'biolab'],
  /** Below this health (share of its forest left, 0 to 100), the dying Weave lashes out. */
  desperateHealth: 30,
  desperateHarm: 0.5,
  clearCost: 40,
  clearHarm: 8,
  burnCost: 5,
  burnHarm: 15,
  burnPollution: 3,
  /** Harvesters stop when its attitude falls below this. */
  harvestMin: -20,
  /** Forest spreads into free plains when it is healthy. */
  spreadHealth: 40,
  spreadChance: 0.006,
  spreadMax: 1,
  /** Attitude thresholds for its responses. */
  hostileAt: -25,
  dangerousAt: -50,
  friendlyAt: 25,
};

/** How the Weave's mood looks from the outside. */
export function weaveMood(attitude: number): string {
  if (attitude <= -60) return 'furious';
  if (attitude <= -25) return 'hostile';
  if (attitude < -5) return 'restless';
  if (attitude <= 5) return 'watchful';
  if (attitude < 25) return 'calm';
  if (attitude < 60) return 'welcoming';
  return 'kindred';
}
