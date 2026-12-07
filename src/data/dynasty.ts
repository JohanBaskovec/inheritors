import type { SkillId } from './traits';

// Family, aging, death and succession.

export interface StartingMember {
  key: string;
  name: string;
  sex: 'f' | 'm';
  age: number;
  traits: string[];
  skills: Record<SkillId, number>;
  /** Keys of parents among the starting members. */
  parents?: string[];
  spouse?: string;
  educated: boolean;
  /** An agenda id: what this person believes the colony should be. */
  belief?: string;
}

export const DYNASTY = {
  /** The starting family. The first member heads the house. */
  /** A fixed family, for tests and examples; each campaign makes its own at random. */
  sample: [
    { key: 'mara', name: 'Mara', sex: 'f', age: 44, traits: ['shrewd', 'ambitious'], skills: { industry: 6, trade: 8, diplomacy: 5, war: 3, science: 2, intrigue: 4 }, spouse: 'ilan', educated: true },
    { key: 'ilan', name: 'Ilan', sex: 'm', age: 47, traits: ['kind', 'cautious'], skills: { industry: 4, trade: 3, diplomacy: 6, war: 2, science: 5, intrigue: 2 }, spouse: 'mara', educated: true },
    { key: 'tomas', name: 'Tomas', sex: 'm', age: 15, traits: ['robust'], skills: { industry: 2, trade: 2, diplomacy: 1, war: 2, science: 1, intrigue: 1 }, parents: ['mara', 'ilan'], educated: false },
    { key: 'sela', name: 'Sela', sex: 'f', age: 11, traits: ['brilliant'], skills: { industry: 1, trade: 1, diplomacy: 1, war: 0, science: 3, intrigue: 0 }, parents: ['mara', 'ilan'], educated: false },
    { key: 'ivo', name: 'Ivo', sex: 'm', age: 6, traits: [], skills: { industry: 0, trade: 1, diplomacy: 1, war: 1, science: 0, intrigue: 1 }, parents: ['mara', 'ilan'], educated: false },
  ] as StartingMember[],
  /** A random founding family: the head's age, the spouse within a few years, and children. */
  founding: { headAge: [38, 52] as [number, number], spouseGap: 6, children: [2, 4] as [number, number], childAge: [3, 17] as [number, number], headFocus: 4 },
  adultAge: 16,
  /** Yearly chance of death by age (upper bound of the band). Checked each season. */
  mortality: [
    { upTo: 5, chance: 0.01 },
    { upTo: 45, chance: 0.004 },
    { upTo: 55, chance: 0.012 },
    { upTo: 65, chance: 0.025 },
    { upTo: 75, chance: 0.06 },
    { upTo: 85, chance: 0.14 },
    { upTo: 200, chance: 0.3 },
  ],
  /** Chance per season a couple has a child, while the younger partner is of age. */
  birthChance: 0.05,
  /** Once a couple has this many children, births are rarer. */
  birthSlowdown: 3,
  birthSlowFactor: 0.35,
  fertileUpTo: 43,
  /** Each birthday from 16 to 50: chance one skill grows by 1. */
  growthChance: 0.5,
  growthUntil: 50,
  maxSkill: 20,
  /** Uploading a mind: credits. The ancestor then advises with a share of their skills. */
  uploadCost: 250,
  advisorShare: 0.5,
  /** Effects of the head's skills (after traits and advisors). */
  effects: {
    buildDiscountPerIndustry: 0.02,
    buildDiscountMax: 0.3,
    priceEdgePerTrade: 0.01,
    priceEdgeMax: 0.2,
    upgradeDiscountPerScience: 0.03,
    upgradeDiscountMax: 0.4,
    offerChancePerDiplomacy: 0.02,
  },
  chronicleLength: 400,
  /** Rival houses school their own: skill points added to one skill at 16. */
  rivalSchooling: 3,
  /** Chance per season an unmarried grown child of a rival house marries. */
  rivalMatchChance: 0.08,
};
