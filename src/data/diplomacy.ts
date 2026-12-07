// Diplomacy between factions: gifts, trade agreements, lent workers,
// alliances, protection and marriages. All numbers are first guesses to tune.

export const DIPLOMACY = {
  /** A gift: opinion per 10 credits, up to a cap. */
  giftPer10: 1,
  giftCap: 30,
  gifts: [100, 300] as number[],
  /** A trade agreement: seasons it runs, credits each side earns a season, and the warmth it brings. */
  tradeSeasons: 16,
  tradeIncome: 12,
  tradeOpinion: 0,
  /** Trade agreements a computer-run house keeps at once, and the opinion it needs to want one. */
  maxTrade: 2,
  tradeWant: 10,
  /** Lent workers: how many, for how long, and the pay per worker a season. */
  workers: 4,
  workerSeasons: 8,
  workerPay: 6,
  /** An alliance and a protection pact: warmth a season while they last. */
  pactOpinion: 1,
  /** Protection: tribute a season from the protected to the protector. */
  tribute: 25,
  /** A protector must field this many times the protected's strength. */
  protectorStrength: 1.5,
  /** Marriage: opinion on the wedding, and warmth a season between houses joined by a living couple. */
  weddingOpinion: 20,
  kinOpinion: 1,
  /** Kin houses go to war with each other this much less readily. */
  kinWar: 0.5,
  /** Breaking a pact by war: the victim's anger, and every other house's. */
  betrayal: -40,
  betrayalOthers: -10,
  /** Refusing an ally's call to arms. */
  refusedCall: -25,
  /** An envoy at their court makes a house this much readier to agree; a spy tells you exactly where they stand. */
  envoyBonus: 15,
  /** How the houses weigh offers (added to their opinion of the one asking). */
  answer: {
    trade: 10,
    merchants: 15,
    alliance: -35,
    sharedFoe: 25,
    protectAsk: -10,
    protectThreat: 30,
    protectOffer: 15,
    workersNeeded: 30,
    workersNotNeeded: -40,
    workersSpare: 20,
    marriage: 5,
  },
  /** The computer: chance a season a house looks for a deal, and to put one to you. */
  aiChance: 0.25,
  aiToPlayer: 0.4,
  maxAlliances: 2,
  /** Opinion it needs to want an alliance; a weak house asks for protection when the strongest hostile house fields this many times its strength. */
  allianceOpinion: 35,
  threatened: 2,
  /** Credits a peaceable house spends on a gift to a hostile, stronger one. */
  aiGiftAbove: 1500,
  /** Share of rival matches made with a friendly house's family rather than the colony. */
  houseMatch: 0.4,
};
