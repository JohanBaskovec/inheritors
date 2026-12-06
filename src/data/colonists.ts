// How the colony's population eats, grows, works and feels.

export const COLONISTS = {
  /** Food eaten per colonist per season (total rounded up). */
  foodPerColonist: 0.5,
  /** Mood drifts halfway to its target each season. Targets: */
  moodBase: 55,
  moodFed: 10,
  /** Mood lost when nobody is fed; scaled by the share left hungry. */
  moodHungry: 40,
  moodCrowded: 25,
  /** Mood lost when more than `idleShare` of colonists have no work. */
  moodIdle: 10,
  idleShare: 0.3,
  /** Below this mood some colonists strike: only `strikeWorkforce` of them work. */
  strikeMood: 35,
  strikeWorkforce: 0.75,
  /** Below this mood one colonist leaves each season. */
  leaveMood: 20,
  /** Share of hungry colonists who leave or die each season. */
  starveLoss: 0.25,
  /** Births need food for all, mood at least this, and free homes. */
  growthMood: 50,
  growthRate: 0.05,
  /** Chance per season a survivor pod from the lost expedition lands, and its size. */
  podChance: 0.04,
  podSize: 3,
};
