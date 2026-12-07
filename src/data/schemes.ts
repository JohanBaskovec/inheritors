// Schemes against other houses. Odds rise with your head of house's intrigue
// (diplomacy for gifts) and fall against a paranoid or cunning target.

import type { SkillId } from './traits';

export interface SchemeDef {
  id: string;
  name: string;
  description: string;
  credits: number;
  influence: number;
  /** Chance of success before skills, in percent. */
  success: number;
  /** Chance of being found out, in percent; higher if the scheme fails. */
  discovery: number;
  skill: SkillId;
  /** Opinion lost with the target if found out. */
  exposedOpinion: number;
  /** Opinion lost with every other house if found out. */
  exposedOthers: number;
  /** Being found out hands the target a claim on you. */
  exposedClaim: boolean;
}

export const SCHEMES: SchemeDef[] = [
  {
    id: 'gifts',
    name: 'Send gifts',
    description: 'Fine alloy, rare seeds and flattering letters. Opinion +10.',
    credits: 100,
    influence: 0,
    success: 100,
    discovery: 0,
    skill: 'diplomacy',
    exposedOpinion: 0,
    exposedOthers: 0,
    exposedClaim: false,
  },
  {
    id: 'rumours',
    name: 'Spread rumours',
    description: 'A scandal costs them a council seat for a year.',
    credits: 0,
    influence: 8,
    success: 60,
    discovery: 25,
    skill: 'intrigue',
    exposedOpinion: 15,
    exposedOthers: 0,
    exposedClaim: false,
  },
  {
    id: 'sabotage',
    name: 'Sabotage their works',
    description: 'Wrecked machines cost them 400 credits and a quarter of their troops.',
    credits: 100,
    influence: 12,
    success: 55,
    discovery: 35,
    skill: 'intrigue',
    exposedOpinion: 25,
    exposedOthers: 3,
    exposedClaim: true,
  },
  {
    id: 'accident',
    name: 'Arrange an accident',
    description: 'Their head of house dies. The heir takes over.',
    credits: 300,
    influence: 25,
    success: 30,
    discovery: 50,
    skill: 'intrigue',
    exposedOpinion: 50,
    exposedOthers: 10,
    exposedClaim: true,
  },
];

export const SCHEME_BY_ID = Object.fromEntries(SCHEMES.map((s) => [s.id, s]));

export const SCHEME_RULES = {
  /** Percent per point of the head's skill. */
  successPerSkill: 2,
  /** Percent less chance of being found out per point of the head's skill. */
  discoveryPerSkill: 1,
  /** Extra chance of being found out when the scheme fails. */
  discoveryOnFailure: 20,
  paranoidTarget: 15,
  /** Percent less success at a house's cunning of 1. */
  cunningTarget: 15,
  minChance: 5,
  maxChance: 95,
  rumourSeasons: 4,
  sabotageWealth: 400,
  sabotageTroops: 0.25,
  giftOpinion: 10,
};
