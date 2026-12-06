// Native clans: the Vael, who have lived with the Weave's spores for millennia.
// All of them are Touched.

export const NATIVES = {
  name: 'Vael',
  plural: 'Vael',
  look: 'tall and slow, with lichen-patterned skin and eyes lit faintly by the spores',
};

export const CLAN_NAMES = ['Tallroot', 'Ashen Hollow', 'the Murmur', 'Glimmerfen', 'Deepcap', 'the Still Water'];
export const CLAN_LEADERS = ['Oru', 'Sefi', 'Anwe', 'Tolo', 'Imri', 'Kasse', 'Vehn', 'Ulla'];

export const CLANS = {
  /** Villages per map, at most; each on a forest hex with forest around it, away from the landing site and each other. */
  count: 3,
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
};
