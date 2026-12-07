// The other founding houses: AI rivals with dynasties and agendas, made anew for each campaign.

export interface HouseDef {
  id: string;
  name: string;
  /** Banner colour on the map and in portraits. */
  color: string;
  /** What its founding head believes (an agenda id). After that, the house believes what its head does. */
  belief: string;
}

/** A line of production a house can build its colony around. */
export type Product = 'alloy' | 'parts' | 'food';

/**
 * A belief about what the colony should be. Every character holds one; a
 * house follows its head's. Aggression and cunning here are only a lean:
 * the head's traits and skills do most of the work (see TEMPER).
 */
export interface Agenda {
  id: string;
  name: string;
  text: string;
  wants: string[];
  laws: Record<string, Record<string, number>>;
  aggression: number;
  cunning: number;
  focus: Product[];
  /** Beliefs it can't stand. */
  opposed: string[];
}

export const AGENDAS: Agenda[] = [
  {
    id: 'industrialists',
    name: 'Industrialists',
    text: 'Wants free markets and free machines.',
    wants: ['alloy', 'parts', 'ore'],
    laws: { tax: { none: 2, levy: -2 }, robotics: { free: 2, licensed: -1, banned: -2 }, ai: { advisors: 1 }, undying: { full: 1 }, war: { claims: 1 } },
    aggression: 0.3,
    cunning: 0.4,
    focus: ['alloy', 'parts'],
    opposed: ['stewards'],
  },
  {
    id: 'stewards',
    name: 'Stewards',
    text: 'Wants a careful colony: fewer machines, no wars of choice.',
    wants: ['food', 'water', 'alloy'],
    laws: { tax: { tithe: 1 }, robotics: { licensed: 2, banned: 1, free: -1 }, ai: { restricted: 1 }, undying: { limited: 2, none: 1 }, war: { claims: 2, open: -2 } },
    aggression: 0.12,
    cunning: 0.2,
    focus: ['food', 'alloy'],
    opposed: ['industrialists', 'militarists'],
  },
  {
    id: 'technocrats',
    name: 'Technocrats',
    text: 'Wants machines and minds set free.',
    wants: ['parts', 'alloy', 'food'],
    laws: { tax: { tithe: 1 }, robotics: { free: 2, banned: -2 }, ai: { advisors: 2, banned: -2 }, undying: { full: 2, none: -2 } },
    aggression: 0.2,
    cunning: 0.5,
    focus: ['alloy', 'parts'],
    opposed: ['traditionalists'],
  },
  {
    id: 'militarists',
    name: 'Militarists',
    text: 'Wants a strong council treasury and the right to fight.',
    wants: ['ore', 'water', 'food'],
    laws: { tax: { levy: 1, none: -1 }, robotics: { licensed: 1 }, ai: { banned: 1 }, undying: { limited: 2 }, war: { open: 2, claims: -1 } },
    aggression: 0.6,
    cunning: 0.3,
    focus: ['alloy'],
    opposed: ['merchants', 'stewards'],
  },
  {
    id: 'merchants',
    name: 'Merchants',
    text: 'Wants low taxes, open trade and peace that keeps it flowing.',
    wants: ['food', 'parts', 'water'],
    laws: { tax: { none: 2, tithe: -1, levy: -2 }, robotics: { free: 1 }, ai: { advisors: 1 }, war: { claims: 1, open: -1 } },
    aggression: 0.17,
    cunning: 0.55,
    focus: ['food', 'parts'],
    opposed: ['militarists'],
  },
  {
    id: 'traditionalists',
    name: 'Traditionalists',
    text: 'Wants the dead left dead and the living in charge.',
    wants: ['food', 'ore', 'alloy'],
    laws: { tax: { tithe: 2 }, robotics: { licensed: 1 }, ai: { banned: 2, advisors: -1 }, undying: { none: 2, full: -2 } },
    aggression: 0.35,
    cunning: 0.3,
    focus: ['alloy', 'food'],
    opposed: ['technocrats'],
  },
];

/** Family names for houses, the player's and the rivals'. Placeholders to grow. */
export const HOUSE_NAMES = [
  'Varga', 'Okafor', 'Lindqvist', 'Sato', 'Demir', 'Achebe', 'Moreau', 'Kowalski', 'Haddad', 'Ferreira',
  'Novak', 'Ishikawa', 'Mbeki', 'Rasmussen', 'Castellanos', 'Volkov', 'Adeyemi', 'Nakamura', 'Petrov', 'Halvorsen',
  'Marchetti', 'Szabo', 'Brennan', 'Takeda', 'Kaur', 'Zielinski', 'Duarte', 'Abara', 'Lund', 'Mwangi',
  'Rios', 'Kessler', 'Toivonen', 'Okoro', 'Varela', 'Hayashi', 'Quist', 'Oyelaran', 'Celik', 'Aldana',
];

/** Banner colours for rival houses: none close to your amber or the Weave's teal. */
export const HOUSE_COLORS = ['#3e9d6a', '#5b82c9', '#c95b63', '#9b6bd1', '#d08a3c', '#c9c35b', '#d16bb0', '#7a8a99'];

/** How many rival houses share the planet. */
export const RIVAL_COUNT = 4;

export const AGENDA_BY_ID = Object.fromEntries(AGENDAS.map((a) => [a.id, a])) as Record<string, Agenda>;

export const lawPreference = (agenda: Agenda, law: string, option: string): number => agenda.laws[law]?.[option] ?? 0;

/**
 * A house's temper comes from its head: the belief's lean, then each trait
 * and the war and intrigue skills. All 0 to 1 once added up.
 */
export const TEMPER = {
  aggression: { ruthless: 0.2, ambitious: 0.15, paranoid: 0.1, kind: -0.15, content: -0.1, cautious: -0.1, generous: -0.05 } as Record<string, number>,
  cunning: { shrewd: 0.1, paranoid: 0.1, greedy: 0.05, ambitious: 0.05, kind: -0.1, generous: -0.05, charismatic: 0.05 } as Record<string, number>,
  perWar: 0.015,
  perIntrigue: 0.025,
  /** Children take a parent's belief: the parent of the blood, else the other, else one of their own. */
  fromBlood: 0.7,
  fromOther: 0.2,
  /** Opinion when a house gets a new head, by how its belief sits with the other's: shared, opposed. */
  sharedBelief: 8,
  opposedBelief: -10,
};
