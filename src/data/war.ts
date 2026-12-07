// Armies and war. Combat is abstract: strength against strength, shaped by
// the commander, fortifications and luck. Starting points to tune.

export const WAR = {
  troopCredits: 30,
  /** Each troop is a colonist taken from the workforce. */
  troopColonists: 1,
  troopUpkeep: 3,
  droneCredits: 60,
  droneParts: 2,
  droneUpkeep: 2,
  droneStrength: 1.5,
  /** Strength per point of the commander's war skill. */
  commandPerWar: 0.04,
  /** Defenders' advantage; a hall is better fortified. */
  defence: 1.25,
  hallDefence: 1.5,
  /** Luck: each side's strength is scaled by up to this much either way. */
  luck: 0.25,
  winnerLoss: [0.1, 0.2] as [number, number],
  loserLoss: [0.3, 0.45] as [number, number],
  /** Siege battles to win before a holding falls. */
  siegeWins: 2,
  hallSiegeWins: 3,
  commanderDeath: 0.05,
  commanderDeathIfLost: 0.12,
  /** Declaring war without a claim (open law only). */
  noClaimInfluence: 20,
  noClaimOpinion: -10,
  /** Opinion of the house you declare war on, and of a house at peace again. */
  warOpinion: -50,
  peaceOpinion: 10,
  truceSeasons: 8,
  score: { battleWon: 10, battleLost: -10, capture: 35, hallCapture: 50, raidLost: -20, raidRepelled: 10 },
  /** Colonist mood each season you are at war. */
  warMood: -2,
  /** Wartime demand for alloy and parts, as a share of the colony's market volume. */
  warDemand: 0.3,
  /** Rivals: chance a season to raid, at aggression 0 and 1. */
  raidChance: [0.25, 0.7] as [number, number],
  raidMinTroops: 4,
  /** Rivals declare war on you only when this hostile and this much stronger. */
  declareOpinion: -40,
  declareStrength: 1.2,
  declareChance: 0.3,
  /** A rival accepts terms at these war scores. */
  whitePeaceScore: -10,
  whitePeaceAfter: 6,
  tributeScore: 40,
  tributeShare: 0.25,
  /** A rival losing this badly offers terms itself; winning this well, it demands them. */
  offerScore: 50,
  demandScore: -50,
  demandTribute: 300,
  /** Share of the house's treasury looted when you take a holding, and its hall. */
  loot: 0.15,
  hallLoot: 0.3,
  /** How the computer's houses make war on anyone, you included. */
  ai: {
    /** Chance a season of declaring, at aggression 1 with one reason; more reasons, more likely. */
    declareChance: 0.15,
    /** Its army against the target's home guard, before it dares. */
    strength: 1.2,
    minTroops: 6,
    /** The target's land must lie within this many hexes of its own. */
    reach: 4,
    /** Hatred enough to be a reason on its own. */
    hatred: -40,
    /** It marches on a holding when its army is at least this share of the defence there; else it stays home. */
    marchAt: 0.9,
    /** Wars between other factions end in white peace after this many seasons, if neither side is winning. */
    peaceAfter: 12,
    /** Troops it wants while at war, against peacetime. */
    atWarTroops: 1.5,
  },
};
