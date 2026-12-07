// Global balance and setup numbers.

export const CONFIG = {
  mapWidth: 48,
  mapHeight: 32,
  /** Leftover goods kept per resource at each site (a group of touching buildings). */
  storageCap: 50,
  /** Share of the build cost returned on demolish. */
  demolishRefund: 0.5,
  goalCredits: 5000,
  goalSeasons: 40,
  /** Terrain guaranteed near the landing site: at least `min` hexes within `radius`. */
  landingNear: [
    { terrain: 'rock', min: 3, radius: 3 },
    { terrain: 'ice', min: 2, radius: 4 },
  ] as const,
};
