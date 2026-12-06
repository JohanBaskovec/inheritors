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

export const SPORES = {
  /** Colony exposure per season: per crew member working at the forest's edge, and per harvester crew. */
  perEdgeCrew: 0.5,
  perHarvesterCrew: 1.5,
  /** Habitat filters clear this much each season. */
  decay: 1,
  /** Masks cut exposure gains to this share. Cost: credits per colonist a season. */
  maskShare: 0.2,
  maskCostPerColonist: 0.5,
  /** Family members breathe this share of the colony's gain; family masks cost a flat fee. */
  familyShare: 0.6,
  familyMaskCost: 10,
  /** Colony stages. */
  dreamsAt: 25,
  whispersAt: 50,
  touchedAt: 75,
  /** Above `touchedAt`, the chance each season that another colonist becomes Touched, up to a share of the colony. */
  touchChance: 0.35,
  touchedShareMax: 0.34,
  /** Touched colonists bring the Weave closer, and unsettle everyone else. */
  attitudePerTouched: 0.1,
  moodPerTouched: 0.2,
  /** Spore storms ridden out. */
  stormExposure: 12,
  /** A family member at this exposure becomes Touched. */
  personTouchedAt: 100,
  /** Communion: once a year, through a Touched family member. */
  communeEvery: 4,
  pactSeasons: 8,
  pactGain: 15,
  pactBreak: 30,
  offeringBiomass: 10,
  offeringGain: 8,
  giftsMinAttitude: 10,
  giftsCost: 5,
  moveGain: 12,
};

export function sporeStage(colony: number): string {
  if (colony >= SPORES.touchedAt) return 'the Touched walk among you';
  if (colony >= SPORES.whispersAt) return 'whispers';
  if (colony >= SPORES.dreamsAt) return 'strange dreams';
  return 'clean air';
}
