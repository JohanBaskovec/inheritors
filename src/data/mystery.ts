// The mystery of the Weave: chapters that unfold over the campaign, and the
// endings they lead to. What the Weave remembers of your house decides what
// it asks of you.

export const CHAPTERS = ['Before', 'Dreams', 'The voice', 'The heart', 'The choice'];

export const MYSTERY = {
  /** Chapter 1 begins when the colony's air carries strange dreams, a family member is Touched, or by year 6. */
  dreamsByTurn: 24,
  /** Chapter 2 needs a communion or three Touched colonists, at least this many seasons after chapter 1. */
  voiceAfter: 4,
  voiceTouched: 3,
  /** Chapter 3 waits until this turn, and this many seasons after chapter 2. */
  heartTurn: 40,
  heartAfter: 8,
  /** What it remembers decides what it asks: partnership below `atonementAt`, atonement below `reckoningAt`, a reckoning above. */
  atonementAt: 60,
  reckoningAt: 150,
  /** A reckoning hurts the Weave's attitude each season until the end. */
  reckoningHarm: 0.5,
  /** The finale comes this many seasons after the heart is found; walking away asks again a year later. */
  choiceAfter: 8,
  askAgain: 4,
  /** The covenant: attitude needed (higher after a reckoning), and a Touched family member. */
  covenantAttitude: 40,
  covenantAttitudeReckoning: 60,
  /** The last fire: troops and credits to burn the heart. */
  fireTroops: 12,
  fireCredits: 400,
  /** After the last fire, forest hexes wither each season. */
  witherPerSeason: 2,
  /** The green dream: the colony's spores at least this high. */
  dreamSpores: 50,
};

export const ENDINGS: Record<string, { name: string; text: string }> = {
  covenant: {
    name: 'The covenant',
    text: 'Your house and the Weave made a covenant. Its forests are open to you; its memory now holds a partner, not a wound.',
  },
  last_fire: {
    name: 'The last fire',
    text: 'Your house burned the heart of the Weave. The forests are dying, the spores have gone quiet, and the world is yours alone.',
  },
  green_dream: {
    name: 'The green dream',
    text: 'Your house breathed with the Weave until there was no line between them. The Touched lead now, and the other houses are afraid.',
  },
};
