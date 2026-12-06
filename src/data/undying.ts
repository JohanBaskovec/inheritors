// Robot bodies and the undying: the dead who keep acting.

export const ROBOTS = {
  /** A robot body costs credits and machine parts; licensed robotics makes it dearer, a ban forbids it. */
  credits: 1200,
  parts: 12,
  /** Each body needs machine parts every season; without them it wears out fast. */
  partsPerSeason: 1,
  wear: 1,
  wearUnfed: 8,
  /** At this much wear the body fails. */
  failAt: 100,
  /** Heirs this old grow impatient with an undying head. */
  impatientAge: 30,
  /** Mind glitches: restoring from a backup. */
  restoreCost: 80,
  restoreWear: 15,
};
