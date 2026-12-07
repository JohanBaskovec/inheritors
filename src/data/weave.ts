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
  /** A season's harm from each source tops out here: past a point, more smoke is no worse to it. */
  maxPollutionHarm: 2,
  maxEdgeHarm: 1.5,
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

/**
 * The Weave in the house campaign: it takes a turn each year as a player
 * does, with its own campaign's tools, and regards every house apart.
 */
/** The Weave's organs, grown on its forest. */
export const ORGANS: readonly string[] = ['spore_tower', 'digester', 'den'];

export const WEAVE_AI = {
  /** Its year's income: biomass from its forest and digesters, spores from towers and the Vael. */
  biomassPerForest: 0.25,
  biomassPerDigester: 6,
  sporesBase: 1,
  sporesPerTower: 2,
  sporesPerClan: 1,
  sporesCap: 40,
  /** Biomass it keeps back each year. */
  reserve: 20,
  /** Growing forest into open plains, away from any house. At most this many a year. */
  growCost: 20,
  growMax: 1,
  /** Organs: at most `organsBase` plus one every `organsEvery` years, up to `organsMax`. */
  organsBase: 2,
  organsEvery: 2,
  organsMax: 10,
  /** Spore towers reach this far: colonists breathe them, and a house's Touched grow. */
  towerRadius: 3,
  towersPerHouse: 3,
  /** Season exposure per tower near your holdings. */
  towerExposure: 0.5,
  /** A year's Touched per tower near a house's holdings, and what fades. */
  towerTouched: 3,
  touchedDecay: 2,
  /** A house this Touched no longer cuts the forest. */
  touchedGentle: 50,
  /** A season's regard per point of a house's Touched: they bring it closer, as yours do. */
  regardPerTouched: 0.03,
  /** With this much biomass, or spores, to spare it overgrows, or storms, a second time in a year. */
  secondOvergrow: 300,
  secondStorm: 20,
  /** Overgrowth: creatures from dens against a holding at the forest's edge. Never a seat. */
  overgrowAt: -50,
  /** What its creatures leave alone: a house's seat and what keeps its people alive. */
  spares: ['hall', 'habitat', 'hydroponics', 'purifier', 'generator'],
  overgrowCost: 30,
  overgrowBase: 3,
  denStrength: 6,
  denRadius: 2,
  holdingDefence: 0.25,
  minDefence: 2,
  overgrowWealth: 100,
  /** Spore storms, once a year, on the house it hates most. */
  stormAt: -25,
  stormCost: 6,
  stormWealth: 150,
  stormTroops: 0.15,
  stormExposure: 12,
  /** Whispers to the houses it likes: a gift of the forest, and the Touched grow. */
  whisperAt: 25,
  whisperCost: 4,
  whisperGift: 40,
  whisperTouched: 5,
  whisperExposure: 3,
  /** Pacts: a house that keeps them never cuts the forest; the Weave gives each year. */
  pactAt: 50,
  pactCost: 10,
  pactYears: 4,
  pactGift: 60,
  /** It starts warmer toward houses whose heads believe in stewardship. */
  stewardStart: 10,
  /** Houses out of land cut the forest at their edge: chance a season, from a base and their head's aggression. */
  clearChance: 0.03,
  clearPerAggression: 0.08,
  clearCost: 60,
  clearAbove: 300,
  clearHarm: 8,
  denLosses: 2,
  /** A hated house whose head is peaceable, or a steward, makes offerings to the forest each year. */
  offeringCost: 100,
  offeringAbove: 400,
  offeringGain: 10,
  offeringAggression: 0.35,
  /** It calls you to communion once a year when it has something to say. */
  callEvery: 4,
};
