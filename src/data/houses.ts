// The four other founding houses: AI rivals with dynasties and agendas.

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

export const HOUSES: HouseDef[] = [
  {
    id: 'okafor',
    name: 'House Okafor',
    color: '#3e9d6a',
    wants: ['alloy', 'parts', 'ore'],
    agenda: 'Industrialists',
    agendaText: 'Wants free markets and free machines.',
    laws: { tax: { none: 2, levy: -2 }, robotics: { free: 2, licensed: -1, banned: -2 }, ai: { advisors: 1 }, undying: { full: 1 }, war: { claims: 1 } },
    aggression: 0.3,
    cunning: 0.4,
    focus: ['alloy', 'parts'],
  },
  {
    id: 'lindqvist',
    name: 'House Lindqvist',
    color: '#5b82c9',
    wants: ['food', 'water', 'alloy'],
    agenda: 'Stewards',
    agendaText: 'Wants a careful colony: fewer machines, no wars of choice.',
    laws: { tax: { tithe: 1 }, robotics: { licensed: 2, banned: 1, free: -1 }, ai: { restricted: 1 }, undying: { limited: 2, none: 1 }, war: { claims: 2, open: -2 } },
    aggression: 0.1,
    cunning: 0.2,
    focus: ['food', 'alloy'],
  },
  {
    id: 'sato',
    name: 'House Sato',
    color: '#c95b63',
    wants: ['parts', 'alloy', 'food'],
    agenda: 'Technocrats',
    agendaText: 'Wants machines and minds set free.',
    laws: { tax: { tithe: 1 }, robotics: { free: 2, banned: -2 }, ai: { advisors: 2, banned: -2 }, undying: { full: 2, none: -2 } },
    aggression: 0.2,
    cunning: 0.5,
    focus: ['alloy', 'parts'],
  },
  {
    id: 'demir',
    name: 'House Demir',
    color: '#9b6bd1',
    wants: ['ore', 'water', 'food'],
    agenda: 'Militarists',
    agendaText: 'Wants a strong council treasury and the right to fight.',
    laws: { tax: { levy: 1, none: -1 }, robotics: { licensed: 1 }, ai: { banned: 1 }, undying: { limited: 2 }, war: { open: 2, claims: -1 } },
    aggression: 0.6,
    cunning: 0.3,
    focus: ['alloy'],
  },
];

export const HOUSE_BY_ID = Object.fromEntries(HOUSES.map((h) => [h.id, h]));

export const lawPreference = (house: HouseDef, law: string, option: string): number => house.laws[law]?.[option] ?? 0;
