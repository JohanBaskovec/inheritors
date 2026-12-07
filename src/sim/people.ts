import { VAEL_WAY_BY_ID, VAEL_WAYS } from '../data/clans';
import { DYNASTY } from '../data/dynasty';
import { AGENDAS, TEMPER } from '../data/houses';
import { NAMES } from '../data/names';
import { RANDOM_TRAITS, SKILLS, TRAITS, type SkillId } from '../data/traits';
import type { Character, Genes, GameState } from './state';

export const GENE_RANGES: Record<keyof Genes, number> = { skin: 6, hair: 7, style: 5, face: 4, eyes: 4 };

const int = (n: number, rand: () => number) => Math.floor(rand() * n) % n;

export function randomGenes(rand: () => number): Genes {
  const g = {} as Genes;
  for (const k of Object.keys(GENE_RANGES) as (keyof Genes)[]) g[k] = int(GENE_RANGES[k], rand);
  return g;
}

/** Each gene from one parent at random, with a small chance of something new. */
export function inheritGenes(a: Genes, b: Genes, rand: () => number): Genes {
  const g = {} as Genes;
  for (const k of Object.keys(GENE_RANGES) as (keyof Genes)[]) {
    g[k] = rand() < 0.08 ? int(GENE_RANGES[k], rand) : rand() < 0.5 ? a[k] : b[k];
  }
  return g;
}

function freeName(state: GameState, sex: 'f' | 'm', rand: () => number): string {
  const taken = new Set(state.characters.filter((c) => c.household && c.died === null).map((c) => c.name));
  const pool = NAMES[sex].filter((n) => !taken.has(n));
  const list = pool.length ? pool : NAMES[sex];
  return list[int(list.length, rand)];
}

export function addTrait(traits: string[], id: string) {
  const opposite = TRAITS[id]?.opposite;
  if (!traits.includes(id) && !(opposite && traits.includes(opposite))) traits.push(id);
}

/** A belief at random. */
export function randomBelief(rand: () => number): string {
  return AGENDAS[int(AGENDAS.length, rand)].id;
}

/** A child's belief: mostly the parent of the blood's, sometimes the other's, now and then their own. */
export function inheritBelief(blood: Character, other: Character | undefined, rand: () => number): string {
  // The Vael keep to their own ways.
  if (VAEL_WAY_BY_ID[blood.belief ?? '']) {
    const r = rand();
    if (r < TEMPER.fromBlood + TEMPER.fromOther && other?.belief && VAEL_WAY_BY_ID[other.belief] && r >= TEMPER.fromBlood) return other.belief;
    return r < TEMPER.fromBlood ? blood.belief! : VAEL_WAYS[int(VAEL_WAYS.length, rand)].id;
  }
  const r = rand();
  if (r < TEMPER.fromBlood && blood.belief) return blood.belief;
  if (r < TEMPER.fromBlood + TEMPER.fromOther && other?.belief) return other.belief;
  return randomBelief(rand);
}

/** A newborn of two parents: inherited looks, beliefs and some inherited traits. `a` is the parent of the blood. */
export function makeChild(state: GameState, a: Character, b: Character, house: string, rand: () => number): Omit<Character, 'id'> {
  const sex = rand() < 0.5 ? 'f' : 'm';
  const traits: string[] = [];
  for (const parent of [a, b]) {
    for (const t of parent.traits) if (rand() < (TRAITS[t]?.inherit ?? 0)) addTrait(traits, t);
  }
  const skills = {} as Record<SkillId, number>;
  for (const s of SKILLS) skills[s.id] = Math.floor((a.skills[s.id] + b.skills[s.id]) / 6) + int(2, rand);
  return {
    name: freeName(state, sex, rand),
    sex,
    house,
    born: state.turn,
    died: null,
    fate: null,
    traits,
    skills,
    parents: [a.id, b.id],
    spouse: null,
    household: a.household ?? b.household,
    belief: inheritBelief(a, b, rand),
    educated: false,
    genes: inheritGenes(a.genes, b.genes, rand),
  };
}

/** A possible spouse for `forChar`, from a rival house or the colony. */
export function makeSuitor(state: GameState, forChar: Character, house: string, rand: () => number): Omit<Character, 'id'> {
  const sex = rand() < 0.5 ? 'f' : 'm';
  // The undying court the young.
  const own = forChar.fate === 'robot' ? 28 : Math.floor((state.turn - forChar.born) / 4);
  const age = Math.max(DYNASTY.adultAge, own - 4 + int(9, rand));
  const traits: string[] = [];
  const picks = 1 + int(2, rand);
  for (let k = 0; k < picks; k++) addTrait(traits, RANDOM_TRAITS[int(RANDOM_TRAITS.length, rand)].id);
  const skills = {} as Record<SkillId, number>;
  for (const s of SKILLS) skills[s.id] = 1 + int(6, rand);
  // Colony notables are specialists.
  if (house === 'colony') skills[SKILLS[int(SKILLS.length, rand)].id] += 5;
  return {
    name: freeName(state, sex, rand),
    sex,
    house,
    born: state.turn - age * 4 - int(4, rand),
    died: null,
    fate: null,
    traits,
    skills,
    parents: [],
    spouse: null,
    household: null,
    belief: randomBelief(rand),
    educated: true,
    genes: randomGenes(rand),
  };
}

/** A member of another house at a given age, with one or two random traits. */
export function makePerson(state: GameState, house: string, age: number, rand: () => number): Omit<Character, 'id'> {
  const sex = rand() < 0.5 ? 'f' : 'm';
  const traits: string[] = [];
  const picks = 1 + int(2, rand);
  for (let k = 0; k < picks; k++) addTrait(traits, RANDOM_TRAITS[int(RANDOM_TRAITS.length, rand)].id);
  const skills = {} as Record<SkillId, number>;
  const grown = Math.min(1, age / 30);
  for (const s of SKILLS) skills[s.id] = Math.round((2 + int(7, rand)) * grown);
  return {
    name: freeName(state, sex, rand),
    sex,
    house,
    born: state.turn - age * 4 - int(4, rand),
    died: null,
    fate: null,
    traits,
    skills,
    parents: [],
    spouse: null,
    household: null,
    belief: randomBelief(rand),
    educated: age >= DYNASTY.adultAge,
    genes: randomGenes(rand),
  };
}
