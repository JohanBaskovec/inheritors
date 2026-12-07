import type { SkillId } from './traits';

// The court: nobles and colony notables hired by a house for its jobs.
// All numbers are first guesses to tune.

export type JobKind = 'minister' | 'director' | 'governor' | 'envoy' | 'spy';

export const JOBS: Record<JobKind, { name: string; skill: SkillId | null; text: string }> = {
  minister: { name: 'Minister', skill: null, text: 'Runs one area for the house in place of its head.' },
  director: { name: 'Director', skill: 'industry', text: 'Manages one building: more output, a smaller crew.' },
  governor: { name: 'Governor', skill: 'diplomacy', text: 'Runs an outpost: claims priced from it cost half per hex, and it brings influence.' },
  envoy: { name: 'Envoy', skill: 'diplomacy', text: "Lives at another house's court: it warms to you, and you hear what it plans." },
  spy: { name: 'Spy', skill: 'intrigue', text: 'Planted in another house: you see around its seat, your schemes against it go better, and the spy may be caught.' },
};

/** What each minister's area is called. */
export const MINISTRIES: Record<SkillId, string> = {
  industry: 'industry',
  trade: 'the treasury',
  diplomacy: 'diplomacy',
  war: 'war',
  science: 'science',
  intrigue: 'intelligence',
};

export const COURT = {
  /** People seeking a place at court at any time, and how long one waits before giving up. */
  seekers: 6,
  seekerSeasons: 8,
  /** A notable's age, and the points added to their one strong skill. */
  seekerAge: [22, 55] as [number, number],
  seekerFocus: 6,
  /** A courtier's wage a season: a base, plus this per point of their best skill. Family members take none. */
  wageBase: 4,
  wagePerSkill: 1.5,
  /** With a minister, an area's skill is the minister's plus a third of the head's. */
  headShare: 1 / 3,
  /** A director adds this share of a building's output per point of industry, at least one unit; and saves one crew. */
  directorPerIndustry: 0.02,
  /** A governor: influence a season per 5 points of diplomacy, at least one. */
  governorInfluencePer: 5,
  /** An envoy: opinion a season, plus one per 7 points of diplomacy, up to a ceiling. */
  envoyOpinion: 1,
  envoyPer: 7,
  envoyCap: 60,
  /** A spy: scheme odds per point of intrigue; chance a season of being caught, less per point of intrigue, more against a cunning house. */
  spySchemePerIntrigue: 1,
  spyCaught: 0.08,
  spyCaughtPerIntrigue: 0.004,
  spyCaughtCunning: 0.08,
  spyCaughtMin: 0.02,
  /** A minister of intelligence at the target's court: catches more spies, foils more schemes (per point of intrigue). */
  counterCaught: 0.004,
  counterScheme: 1,
  /** Being caught: the target's opinion of the spy's house. */
  spyCaughtOpinion: -25,
  /** Strength of a house's army per point of its war skill (head or minister). */
  warPerPoint: 0.01,
  /** Loyalty: where it settles (from this), how fast, and when a courtier walks out. */
  loyaltyBase: 58,
  loyaltyStart: 60,
  loyaltyDrift: 0.25,
  loyaltyTraits: { content: 10, kind: 5, ambitious: -12, greedy: -8, paranoid: -5 } as Record<string, number>,
  /** The head's manner: per point of diplomacy over 5, and traits. */
  loyaltyPerDiplomacy: 2,
  headTraits: { charismatic: 10, kind: 6, generous: 6, paranoid: -10, ruthless: -6, greedy: -4 } as Record<string, number>,
  unpaid: -15,
  quitBelow: 25,
  quitChance: 0.15,
  /** A raise: asked by the ambitious or greedy, now and then, when loyalty is lowish. */
  raiseBelow: 55,
  raiseChance: 0.06,
  raiseShare: 0.5,
  raiseLoyalty: 20,
  refuseLoyalty: -15,
  /** The computer's houses: credits kept beyond the reserve before hiring, and their courts' size. */
  aiHireMargin: 900,
  /** Seasons of wages a computer-run house keeps in hand before hiring, and below which it lets notables go. */
  aiWageSeasons: 12,
  aiFireSeasons: 3,
  /** How much a computer-run house cares about each ministry. */
  aiAreaWeight: { industry: 1.2, trade: 1.2, science: 0.8, diplomacy: 0.5, war: 0.4, intrigue: 0.3 } as Record<string, number>,
  aiMinisters: [1, 4] as [number, number],
  aiMinisterGain: 3,
  /** Courtiers with loyalty under this can be lured away by a house offering more. */
  lureBelow: 40,
  lureWage: 1.3,
  lureChance: 0.1,
};
