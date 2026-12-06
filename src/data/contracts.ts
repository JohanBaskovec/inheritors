// How contract offers are made and what breaking them costs.

export const CONTRACTS = {
  /** Chance per season of a new offer, while fewer than `maxOffers` are open. */
  offerChance: 0.3,
  maxOffers: 2,
  /** No offers before this turn, so the first seasons stay simple. */
  firstOfferTurn: 3,
  /** Seasons an offer stays open. */
  offerSeasons: 2,
  /** Share of offers where you supply (the rest: you buy). */
  supplyShare: 0.7,
  /** Units per season, by good. */
  amounts: { ore: [6, 12], alloy: [3, 8], parts: [1, 2], water: [6, 12], food: [4, 10] } as Record<string, [number, number]>,
  durations: [8, 12, 20],
  /** Fixed price as a share of the market price when offered. */
  supplyPrice: [1.05, 1.3],
  purchasePrice: [0.75, 0.95],
  /** Per unit short, as a share of the contract price. */
  shortfallPenalty: 0.5,
  /** Cancelling costs this many seasons of the contract's value. */
  cancelSeasons: 2,
  opinionKept: 1,
  opinionShort: -5,
  opinionCompleted: 5,
  opinionCancelled: -15,
};
