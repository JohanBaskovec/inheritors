// Numbers for rival houses, influence and the council. Starting points to tune.

export const POLITICS = {
  /** Influence: the political currency. */
  startingInfluence: 5,
  influenceBase: 1,
  /** One extra influence a season per this many points of the head's diplomacy. */
  influencePerDiplomacy: 5,
  influencePerHall: 1,
  maxInfluence: 50,

  /** Council seats: 1, plus wealth, land, influence and halls taken, up to the cap. */
  seatCap: 8,
  creditsPerSeat: 1500,
  landPerSeat: 40,
  influencePerSeat: 15,
  /** The computer's houses propose a motion when they can spend this much influence. */
  aiProposeAbove: 10,
  /** Rivals: holdings per extra seat (the hall counts). */
  holdingsPerSeat: 2,

  /** The council meets every spring from year 2. */
  sessionEvery: 4,
  proposeCost: 10,
  lobbyCost: 6,
  /** Rival votes this close to undecided can be lobbied. */
  waverBelow: 8,
  /** Opinion changes when you vote with or against a proposing house. */
  opinionProposer: 5,
  /** ...and with or against a house that cares strongly about the law. */
  opinionCares: 3,

  /** The federation: leaving and coming back. */
  federation: {
    /** Opinion every member loses of a house that leaves. */
    leaveOpinion: -20,
    /** Seasons out, at peace with every member, before a house may ask to come back. */
    rejoinAfter: 8,
    /** A member answering a call to arms, and one staying out: the attacked member's opinion of it. */
    answeredOpinion: 15,
    ignoredOpinion: -10,
    /** A member's vote on a call to arms: for when its fondness for the victim, less half its dislike of the attacker, plus its aggression × this, is above zero. */
    callAggression: 30,
    callBias: -10,
  },
  rivals: {
    startingWealth: [1400, 2400] as [number, number],
    /** Open, unforested hexes a seat needs within 4 (of 61), so it has room to grow. */
    openAroundSeat: 30,
    /** Colonists a house keeps at work, whatever troops it wants. */
    keepColonists: 8,
    /** Share of its people a house keeps at work, however hard the war. */
    workShare: 0.6,
    startingTroops: 8,
    /** Extra starting and target troops at aggression 1. */
    troopsPerAggression: 12,
    /** Share of those troops a house lands with; it recruits the rest as its colony grows. */
    landedTroopShare: 0.5,
    /** A house wants its full troops once it has this many buildings. */
    fullTroopsAt: 12,
    incomeBase: 30,
    incomePerHolding: 15,
    incomeRandom: 20,
    troopCost: 30,
    troopUpkeep: 2,
    /** Rivals recruit only while wealthier than this. */
    recruitAbove: 1200,
    /** A new head halves how strongly the house remembers you. */
    opinionKeptOnSuccession: 0.5,
    /** Seats lost while a scandal lasts. */
    scandalSeats: 1,
  },
};
