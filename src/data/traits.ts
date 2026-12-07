// Character traits. Skill modifiers apply to whoever has the trait; the
// other effects apply only while that character heads the house.

export type SkillId = 'industry' | 'trade' | 'diplomacy' | 'war' | 'science' | 'intrigue';

export const SKILLS: { id: SkillId; name: string; effect: string }[] = [
  { id: 'industry', name: 'Industry', effect: 'cheaper buildings and roads' },
  { id: 'trade', name: 'Trade', effect: 'better market prices' },
  { id: 'diplomacy', name: 'Diplomacy', effect: 'more contract offers, warmer houses' },
  { id: 'war', name: 'War', effect: 'stronger armies; a warlike house' },
  { id: 'science', name: 'Science', effect: 'cheaper automation upgrades' },
  { id: 'intrigue', name: 'Intrigue', effect: 'better schemes and spies; a scheming house' },
];

export interface TraitDef {
  id: string;
  name: string;
  description: string;
  skills?: Partial<Record<SkillId, number>>;
  /** Colonist mood while this character heads the house. */
  mood?: number;
  /** Multiplies the yearly chance of death. */
  mortality?: number;
  /** Chance a child inherits it from a parent who has it. 0 = learned, never inherited. */
  inherit: number;
  /** Traits that can't be held together. */
  opposite?: string;
  /** Only gained through play, never handed out at random. */
  acquired?: boolean;
}

export const TRAIT_LIST: TraitDef[] = [
  { id: 'shrewd', name: 'Shrewd', description: 'Reads people and prices.', skills: { trade: 2, diplomacy: 1, intrigue: 1 }, inherit: 0.15 },
  { id: 'ambitious', name: 'Ambitious', description: 'Wants more, always.', skills: { industry: 2, war: 1 }, mood: -3, inherit: 0.1, opposite: 'content' },
  { id: 'content', name: 'Content', description: 'Happy with what the house has.', skills: { industry: -1 }, mood: 3, inherit: 0.1, opposite: 'ambitious' },
  { id: 'greedy', name: 'Greedy', description: 'Counts every credit twice.', skills: { trade: 3, diplomacy: -2 }, inherit: 0.1, opposite: 'generous' },
  { id: 'generous', name: 'Generous', description: 'Gives freely, is loved for it.', skills: { trade: -1, diplomacy: 2 }, mood: 3, inherit: 0.1, opposite: 'greedy' },
  { id: 'brilliant', name: 'Brilliant', description: 'A rare mind.', skills: { science: 3, industry: 1 }, inherit: 0.3 },
  { id: 'kind', name: 'Kind', description: 'Cares for the colonists.', skills: { diplomacy: 2 }, mood: 5, inherit: 0.1, opposite: 'ruthless' },
  { id: 'ruthless', name: 'Ruthless', description: 'Gets results, whatever the cost.', skills: { war: 2, industry: 1 }, mood: -5, inherit: 0.1, opposite: 'kind' },
  { id: 'paranoid', name: 'Paranoid', description: 'Trusts no one.', skills: { diplomacy: -2, war: 1, intrigue: 2 }, inherit: 0.1 },
  { id: 'charismatic', name: 'Charismatic', description: 'People listen.', skills: { diplomacy: 3 }, mood: 2, inherit: 0.25 },
  { id: 'cautious', name: 'Cautious', description: 'Measures twice.', skills: { industry: 1 }, mortality: 0.8, inherit: 0.1 },
  { id: 'lazy', name: 'Lazy', description: 'Tomorrow will do.', skills: { industry: -2, science: -1 }, inherit: 0.1 },
  { id: 'robust', name: 'Robust', description: 'Rarely ill.', mortality: 0.5, inherit: 0.35, opposite: 'sickly' },
  { id: 'sickly', name: 'Sickly', description: 'Often ill.', mortality: 2, inherit: 0.3, opposite: 'robust' },
  {
    id: 'touched',
    name: 'Touched',
    description: 'Hears the Weave through the spores. Can speak with it, but is never quite alone.',
    skills: { diplomacy: 1, science: 1 },
    inherit: 0.15,
    acquired: true,
  },
  {
    id: 'resentful',
    name: 'Resentful',
    description: 'Was made to wait for what was theirs.',
    skills: { diplomacy: -1 },
    mood: -2,
    inherit: 0,
    acquired: true,
  },
  {
    id: 'diverged',
    name: 'Diverged',
    description: 'A mind that has drifted from the person it was copied from.',
    skills: { diplomacy: -1, science: 1 },
    inherit: 0,
    acquired: true,
  },
];

/** Traits that can be handed out at random to new people. */
export const RANDOM_TRAITS = TRAIT_LIST.filter((t) => !t.acquired);

export const TRAITS = Object.fromEntries(TRAIT_LIST.map((t) => [t.id, t])) as Record<string, TraitDef>;
