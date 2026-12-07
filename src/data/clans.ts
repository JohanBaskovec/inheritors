// Native clans: the Vael, who have lived with the Weave's spores for millennia.
// All of them are Touched.

export const NATIVES = {
  name: 'Vael',
  plural: 'Vael',
  look: 'tall and slow, with lichen-patterned skin and eyes lit faintly by the spores',
};

export const CLAN_NAMES = ['Tallroot', 'Ashen Hollow', 'the Murmur', 'Glimmerfen', 'Deepcap', 'the Still Water', 'Mossward', 'the Long Shade'];
export const CLAN_LEADERS = ['Oru', 'Sefi', 'Anwe', 'Tolo', 'Imri', 'Kasse', 'Vehn', 'Ulla'];
/** Vael names: one name each, no family name. */
export const VAEL_NAMES = [
  'Oru', 'Sefi', 'Anwe', 'Tolo', 'Imri', 'Kasse', 'Vehn', 'Ulla', 'Esk', 'Lio', 'Maru', 'Tesse', 'Hollin', 'Ree', 'Sabe', 'Ondo', 'Yeva', 'Kell', 'Amri', 'Tuvi',
  'Nesh', 'Ilo', 'Fen', 'Wero', 'Saal', 'Pim', 'Ruun', 'Ashe', 'Dov', 'Keela', 'Mosse', 'Tarn', 'Ivi', 'Lune', 'Bram', 'Ode',
];

/** A Vael clan's way of life: what its leader believes. A clan acts as its leader does. */
export interface VaelWay {
  id: string;
  name: string;
  text: string;
  /** 0 to 1: how readily it fights. */
  aggression: number;
  /** How readily it raids its neighbours' stores (raiders 1). */
  raid: number;
  /** How readily it trades with the houses (traders 1). */
  trade: number;
  /** How much what is done to the forest moves it. */
  reverence: number;
  /** How hard it is to drive out. */
  defence: number;
}

export const VAEL_WAYS: VaelWay[] = [
  { id: 'reverent', name: 'Reverent', text: 'Keepers of the Weave: they bless those who spare its forest and turn on those who cut it.', aggression: 0.35, raid: 0.3, trade: 0.3, reverence: 2, defence: 1 },
  { id: 'traders', name: 'Traders', text: 'They carry biomass and medicine to any house that deals fairly with them.', aggression: 0.1, raid: 0, trade: 1, reverence: 1, defence: 1 },
  { id: 'wary', name: 'Wary', text: 'They keep to the deep forest, slow to trust anyone and hard to drive out.', aggression: 0.15, raid: 0.1, trade: 0.2, reverence: 1, defence: 2 },
  { id: 'raiders', name: 'Raiders', text: 'They take what they want from the stores of weak neighbours.', aggression: 0.7, raid: 1, trade: 0.2, reverence: 0.7, defence: 1.2 },
];
export const VAEL_WAY_BY_ID: Record<string, VaelWay> = Object.fromEntries(VAEL_WAYS.map((w) => [w.id, w]));

export const CLANS = {
  /** Villages per map, drawn between these, at most; each on a forest hex with forest around it, away from the landing site and each other. */
  count: [2, 4] as [number, number],
  clearOfLanding: 5,
  apart: 4,
  minForestAround: 3,
  people: [10, 18] as [number, number],

  /** Opinion each season: drifts toward the Weave's mood, and each building within `nearRadius` of the village troubles them. */
  weaveShare: 0.04,
  perNearBuilding: 1,
  nearRadius: 2,
  /** Clearing forest: near a village, or anywhere. */
  clearNear: 10,
  clearAnywhere: 2,

  giftCost: 50,
  giftOpinion: 12,

  /** Trade: they sell biomass and medicine at a share of market price. */
  tradeMin: 0,
  tradeBiomass: 4,
  tradeMedicine: 1,
  tradePriceShare: 0.6,
  tradeOpinion: 1,

  /** Hired Vael work without food or housing, for wages; they take the forest jobs, sparing your colonists the spores. */
  hireMin: 20,
  hireShare: 0.25,
  wage: 5,
  sporesPerHired: 1,

  /** Allies fight beside your army and bring the Weave closer; speaking for an alliance needs a Touched voice. */
  allyMin: 50,
  allyKeep: 25,
  allyStrength: 0.3,
  allyWeave: 0.2,

  /** Protection: nothing is built, cleared or paved next to the village. */
  protectOpinion: 15,
  protectGrowth: 0.5,
  protectWeave: 0.1,
  unprotectOpinion: 20,

  /** Displacement: driving a clan out by force. */
  displaceTroops: 6,
  displaceWeave: 20,
  displaceOthers: 30,
  displaceLoot: { biomass: 20, medicine: 6 },

  /** Hostile clans raid; friendly ones send help. */
  hostileAt: -40,
  friendlyAt: 30,
  opinionCap: 100,

  /** A clan's warriors: this share of its people, times its way's defence when it defends. */
  warriorShare: 0.3,
  /** Raids: hexes from the village a raid reaches; a season's chance (× the way's raid, plus aggression for a hated house); goods carried off; how many times its warriors a house's home guard must be to drive them back. */
  raidReach: 6,
  raidChance: 0.2,
  raidHatred: 0.25,
  raidTake: 15,
  raidRepel: 1.2,
  /** A raid's toll on the raided house's opinion of the clan (half if driven off). */
  raidAnger: -20,
  /** Traders: houses a trading clan deals with each season besides you, and the warmth it brings. */
  tradePartners: 2,
  /** A house raided into hatred drives the clan out if its army is this many times the clan's warriors and its head is aggressive enough. */
  retaliateStrength: 1.5,
  retaliateAggression: 0.3,
  retaliateHatred: -40,
  /** A clan grows by one every this many seasons, up to a size. */
  growEvery: 6,
  maxPeople: 30,
  /** A clan's family: children of the head, and the chance a season each grown, unmarried member marries within the clan. */
  matchChance: 0.08,
};
