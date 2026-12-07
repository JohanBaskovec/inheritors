// How the colony market works. Starting points to tune.

export const MARKET = {
  /**
   * Each unit bought or sold moves the price by this share, divided by the
   * good's depth (`volume`): selling 10 alloy (depth 30) takes about 10% off.
   */
  impact: 0.3,
  /** How strongly the balance price follows what the planet uses over what it makes. */
  elasticity: 0.8,
  /** Share of the gap to the balance price closed between seasons. */
  smoothing: 0.5,
  /** The balance price stays within these multiples of the base price. */
  floor: 0.2,
  ceiling: 5,
  /** Seasons of price history kept for charts. */
  historyLength: 40,
  /** A new order from the screen: sell no lower than, or buy no higher than, this share of today's price. */
  sellBelow: 0.75,
  buyAbove: 1.25,
};
