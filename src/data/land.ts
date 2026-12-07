// Land claims: who may build where. All numbers are first guesses to tune.

export const LAND = {
  /** Hexes around the landing site claimed at the start (forest left out). */
  startRadius: 2,
  /** Credits to claim a hex, before distance. */
  claimBase: 5,
  /** Extra credits per hex of distance from your nearest centre: the capital or an outpost. */
  claimPerHex: 3,
  /** Weave attitude lost when you claim a hex of its forest. */
  forestHarm: 3,
  /** How far a house sees from any hex of its land... */
  sight: 3,
  /** ...and from its capital and its outposts. */
  centreSight: 5,
};
