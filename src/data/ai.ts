// How the computer plays a house. Starting points to tune.

export const AI = {
  /** Credits always kept back, on top of troop pay. */
  reserve: 60,
  /** Seasons of troop pay kept back. */
  upkeepSeasons: 4,
  /** Most buildings it places in one season. */
  buildsPerSeason: 4,
  /** Longest road it lays to reach a new building. */
  maxRoad: 6,
  /** Goods for sale piled at a site without a depot before it builds one there. */
  strandedGoods: 8,
  /** Spare power it keeps before growing. */
  spareStart: 3,
  /** A house that sells food grows this much past what its colonists eat. */
  foodToSell: 8,
  /** Seasons of meals it keeps in store before selling food. */
  foodSeasonsKept: 2,
  /** It sells no lower than this share of a good's base price, and buys no higher than this share. */
  sellFloor: 0.5,
  buyCeiling: 1.5,
  /** Alloy kept for its fabricators before selling. */
  alloyKept: 6,
  /** One machine part counts as this many alloy when choosing what to grow. */
  partsWeight: 3,
  /** Buildings it mechanizes when it has credits to spare, if worked by hand. */
  mechanize: ['smelter', 'fabricator', 'mine', 'hydroponics', 'purifier', 'generator'] as string[],
  /** It mechanizes only once it has this many buildings. */
  upgradeFromBuildings: 12,
  /** Credits it keeps beyond an upgrade's price before paying for one. */
  upgradeMargin: 300,
  /** Machine parts it keeps (or buys) for its next upgrade. */
  partsForUpgrade: 2,
  /** Its land reaching this many hexes from every centre, it builds an outpost at the far edge. */
  outpostAt: 5,
  /** Credits it keeps beyond an outpost's price before building one. */
  outpostMargin: 100,
  /** Known rich ground is worth this many hexes of road (and poor ground costs as many). */
  richWorth: 2,
  /** It surveys one hex a season within this many hexes of its land, keeping this much to spare. */
  surveyReach: 3,
  surveyMargin: 150,
  /** Credits it keeps beyond an extractor's price before building one. */
  extractorMargin: 100,
};
