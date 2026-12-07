// Playing the Weave: numbers for the second campaign. One turn is a year.
// The Weave's biomass is kept in `credits` and its spores in `influence`.

export const WEAVE_PLAY = {
  years: 40,
  /** Forest grows over more of the map at the start: the Weave held this land before the newcomers. */
  forestThreshold: 0.52,
  startBiomass: 120,
  startSpores: 6,

  /** Income each year. */
  biomassPerForest: 1,
  biomassPerLobeForest: 0.5,
  biomassPerDigester: 6,
  sporesBase: 1,
  sporesPerTower: 2,
  sporesPerClan: 1,
  sporesPerAbsorbed: 2,
  sporesCap: 60,

  /** Growing into an empty plains hex next to the forest. */
  growCost: 20,

  /** Spore towers make the newcomers' colonists Touched within this radius. */
  towerRadius: 3,
  towerTouched: 3,
  /** At most this many towers reach one house. */
  towersPerHouse: 3,
  /** Towers near a house frighten it too. */
  towerFear: 2,
  /** A house with any holding at the forest's edge breathes a little too; filters and medicine clear some each year. */
  edgeTouched: 1,
  touchedDecay: 2,
  /** Houses whose colonists wear filters breathe less. */
  filteredHouse: 'sato',
  filterShare: 0.5,
  absorbedAt: 100,

  /** Overgrowing a holding: creatures from dens within `denRadius`, against the house's troops. */
  overgrowCost: 30,
  overgrowBase: 3,
  denStrength: 6,
  denRadius: 2,
  holdingDefence: 0.25,
  hallDefence: 1,
  minDefence: 2,
  overgrowWealth: 100,
  overgrowFear: 20,

  /** Spore storms and whispers. */
  stormCost: 6,
  stormWealth: 150,
  stormTroops: 0.15,
  stormFear: 15,
  stormTouched: 10,
  stormTrust: -10,
  whisperCost: 4,
  whisperTrust: 12,
  whisperTouched: 3,
  pactCost: 10,
  pactTrust: 60,

  /** The heart: its own defence, plus dens near it and the native clans. */
  heartDefence: 8,
  heartPerClan: 2,

  /** Lobes cut off from the heart yield less and may break away. */
  lobeBreakSize: 3,
  lobeBreakChance: 0.25,

  /** The newcomers. */
  /** Out of open land, a house willing to cut the forest clears a hex with this chance a year, at this cost. */
  expandChance: 0.55,
  clearCost: 60,
  /** A frightened house that loses its hall flees the surface. */
  fleeFear: 60,
  pollutionChance: 0.12,
  denLosses: 2,
  marchFear: 50,
  /** No house marches on the heart before this year; the Militarists march whenever they distrust you after it. */
  marchFromYear: 8,
  militaristTrust: 10,
  marchTroops: 15,
  marchFailFear: 20,
  fearDecay: 5,
  trustDrift: 3,
  /** Lost when the forest is this small a share of where it began. */
  loseForestShare: 0.1,
};
