// The other founding houses: AI rivals with dynasties and agendas, made anew for each campaign.

export interface HouseDef {
  id: string;
  name: string;
  /** Banner colour on the map and in portraits. */
  color: string;
  /** Goods this house tends to trade, most likely first. */
  wants: string[];
  agenda: string;
  agendaText: string;
  /** How much the house likes each law option, −2 to +2; unlisted options are 0. */
  laws: Record<string, Record<string, number>>;
  /** 0 to 1: how readily it arms and goes to war. */
  aggression: number;
  /** 0 to 1: how readily it schemes. */
  cunning: number;
  /** What its colony makes to sell, in the order it builds them. */
  focus: Product[];
}

/** A line of production a house can build its colony around. */
export type Product = 'alloy' | 'parts' | 'food';

/**
 * What a house stands for. Each rival house gets one at random, with its
 * aggression and cunning drawn from the ranges given.
 */
export interface Agenda {
  id: string;
  name: string;
  text: string;
  wants: string[];
  laws: Record<string, Record<string, number>>;
  aggression: [number, number];
  cunning: [number, number];
  focus: Product[];
}

export const AGENDAS: Agenda[] = [
  {
    id: 'industrialists',
    name: 'Industrialists',
    text: 'Wants free markets and free machines.',
    wants: ['alloy', 'parts', 'ore'],
    laws: { tax: { none: 2, levy: -2 }, robotics: { free: 2, licensed: -1, banned: -2 }, ai: { advisors: 1 }, undying: { full: 1 }, war: { claims: 1 } },
    aggression: [0.2, 0.4],
    cunning: [0.3, 0.5],
    focus: ['alloy', 'parts'],
  },
  {
    id: 'stewards',
    name: 'Stewards',
    text: 'Wants a careful colony: fewer machines, no wars of choice.',
    wants: ['food', 'water', 'alloy'],
    laws: { tax: { tithe: 1 }, robotics: { licensed: 2, banned: 1, free: -1 }, ai: { restricted: 1 }, undying: { limited: 2, none: 1 }, war: { claims: 2, open: -2 } },
    aggression: [0.05, 0.2],
    cunning: [0.1, 0.3],
    focus: ['food', 'alloy'],
  },
  {
    id: 'technocrats',
    name: 'Technocrats',
    text: 'Wants machines and minds set free.',
    wants: ['parts', 'alloy', 'food'],
    laws: { tax: { tithe: 1 }, robotics: { free: 2, banned: -2 }, ai: { advisors: 2, banned: -2 }, undying: { full: 2, none: -2 } },
    aggression: [0.1, 0.3],
    cunning: [0.4, 0.6],
    focus: ['alloy', 'parts'],
  },
  {
    id: 'militarists',
    name: 'Militarists',
    text: 'Wants a strong council treasury and the right to fight.',
    wants: ['ore', 'water', 'food'],
    laws: { tax: { levy: 1, none: -1 }, robotics: { licensed: 1 }, ai: { banned: 1 }, undying: { limited: 2 }, war: { open: 2, claims: -1 } },
    aggression: [0.5, 0.7],
    cunning: [0.2, 0.4],
    focus: ['alloy'],
  },
  {
    id: 'merchants',
    name: 'Merchants',
    text: 'Wants low taxes, open trade and peace that keeps it flowing.',
    wants: ['food', 'parts', 'water'],
    laws: { tax: { none: 2, tithe: -1, levy: -2 }, robotics: { free: 1 }, ai: { advisors: 1 }, war: { claims: 1, open: -1 } },
    aggression: [0.1, 0.25],
    cunning: [0.4, 0.7],
    focus: ['food', 'parts'],
  },
  {
    id: 'traditionalists',
    name: 'Traditionalists',
    text: 'Wants the dead left dead and the living in charge.',
    wants: ['food', 'ore', 'alloy'],
    laws: { tax: { tithe: 2 }, robotics: { licensed: 1 }, ai: { banned: 2, advisors: -1 }, undying: { none: 2, full: -2 } },
    aggression: [0.25, 0.45],
    cunning: [0.2, 0.4],
    focus: ['alloy', 'food'],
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

export const lawPreference = (house: HouseDef, law: string, option: string): number => house.laws[law]?.[option] ?? 0;
