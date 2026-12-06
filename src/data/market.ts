// How colony market prices move.

export const MARKET = {
  /** How strongly price follows the demand/supply ratio. */
  elasticity: 0.8,
  /** Share of the gap to the target price closed each season. */
  smoothing: 0.5,
  /** Random wander of the rest of the colony's supply and demand per season. */
  drift: 0.1,
  /** Pull of that wander back toward normal per season. */
  revert: 0.1,
  driftMin: 0.6,
  driftMax: 1.5,
  /** Seasons of price history kept for charts. */
  historyLength: 40,
};
