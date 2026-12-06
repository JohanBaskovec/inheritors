// Global balance and setup numbers for the Phase 0 prototype.

export const CONFIG = {
  mapWidth: 20,
  mapHeight: 14,
  /** Leftover goods kept per resource in each connected network. */
  storageCap: 50,
  roadCost: 10,
  /** Share of the build cost returned on demolish. */
  demolishRefund: 0.5,
  goalCredits: 5000,
  goalSeasons: 40,
  /** Minimum rock hexes guaranteed within `landingRockRadius` of the landing site. */
  landingRockMin: 3,
  landingRockRadius: 3,
};
