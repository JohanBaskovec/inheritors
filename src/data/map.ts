// How a planet is laid out. Thresholds apply to smooth noise between 0 and 1.

export const MAP = {
  terrain: {
    /** Coldness (nearness to a pole, plus noise) above which the ground is ice. */
    ice: 0.97,
    /** ...and tundra. */
    tundra: 0.87,
    /** Elevation above which the ground is bare rock. */
    rock: 0.7,
    /** ...and highlands. */
    highlands: 0.62,
    /** Heat above which raised ground is volcanic. */
    volcanic: 0.75,
    volcanicElevation: 0.5,
    /** Wetness above which low ground is marsh. */
    marsh: 0.63,
    marshElevation: 0.48,
    /** Wetness below which the ground is dust flats. */
    dust: 0.37,
    /** One crater per this many hexes. */
    hexesPerCrater: 160,
    /** Chance each neighbour of a crater's centre is part of it. */
    craterSpread: 0.45,
  },
};
