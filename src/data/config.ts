// Global balance and setup numbers.

export const CONFIG = {
  mapWidth: 20,
  mapHeight: 14,
  /** Leftover goods kept per resource at each site (a group of touching buildings). */
  storageCap: 50,
  /** Share of the build cost returned on demolish. */
  demolishRefund: 0.5,
  /** Hexes around each house's seat that no one else may build on, until land claims come. */
  homeRadius: 2,
  goalCredits: 5000,
  goalSeasons: 40,
  /** Terrain guaranteed near the landing site: at least `min` hexes within `radius`. */
  landingNear: [
    { terrain: 'rock', min: 3, radius: 3 },
    { terrain: 'ice', min: 2, radius: 4 },
  ] as const,
};
