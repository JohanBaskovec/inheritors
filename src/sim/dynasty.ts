import { player } from './factions';
import { isRobot, robotSeason } from './undying';
import { DYNASTY, type StartingMember } from '../data/dynasty';
import { NAMES } from '../data/names';
import { RANDOM_TRAITS, SKILLS, TRAITS, type SkillId } from '../data/traits';
import { handleDeath, queueEvent } from './events';
import { ageOf, charById, chronicle, fullName, livingFamily, playerHouseId } from './family';
import { addTrait, makeChild, randomGenes } from './people';
import type { Character, GameState } from './state';

/** The starting family, from the dynasty data. */
/**
 * A founding family at random: a head in middle age with two traits and one
 * strong skill, a spouse, and a few children. Names don't repeat.
 */
export function randomFamily(rand: () => number): StartingMember[] {
  const F = DYNASTY.founding;
  const int = (n: number) => Math.floor(rand() * n) % n;
  const between = ([lo, hi]: [number, number]) => lo + int(hi - lo + 1);
  const used = new Set<string>();
  const name = (sex: 'f' | 'm') => {
    const free = NAMES[sex].filter((n) => !used.has(n));
    const n = free[int(free.length)];
    used.add(n);
    return n;
  };
  const traits = (n: number) => {
    const out: string[] = [];
    for (let k = 0; k < n * 3 && out.length < n; k++) addTrait(out, RANDOM_TRAITS[int(RANDOM_TRAITS.length)].id);
    return out;
  };
  const skills = (age: number, focus = 0) => {
    const grown = Math.min(1, age / 30);
    const out = {} as Record<SkillId, number>;
    for (const s of SKILLS) out[s.id] = Math.round((2 + int(6)) * grown);
    if (focus) out[SKILLS[int(SKILLS.length)].id] += focus;
    return out;
  };
  const headSex = rand() < 0.5 ? 'f' : 'm';
  const headAge = between(F.headAge);
  const spouseAge = Math.max(DYNASTY.adultAge + 10, headAge - F.spouseGap + int(F.spouseGap * 2 + 1));
  const members: StartingMember[] = [
    { key: 'head', name: name(headSex), sex: headSex, age: headAge, traits: traits(2), skills: skills(headAge, F.headFocus), spouse: 'spouse', educated: true },
    { key: 'spouse', name: name(headSex === 'f' ? 'm' : 'f'), sex: headSex === 'f' ? 'm' : 'f', age: spouseAge, traits: traits(2), skills: skills(spouseAge), spouse: 'head', educated: true },
  ];
  const youngest = Math.min(headAge, spouseAge) - 20;
  const ages = Array.from({ length: between(F.children) }, () => Math.min(youngest, between(F.childAge))).sort((a, b) => b - a);
  ages.forEach((age, k) => {
    const sex = rand() < 0.5 ? 'f' : 'm';
    members.push({ key: `child${k}`, name: name(sex), sex, age, traits: traits(rand() < 0.5 ? 1 : 0), skills: skills(age), parents: ['head', 'spouse'], educated: age >= DYNASTY.adultAge });
  });
  return members;
}

export function newFamily(state: GameState, rand: () => number, members: StartingMember[] = randomFamily(rand)) {
  const house = playerHouseId(state);
  const ids = new Map<string, number>();
  for (const m of members) ids.set(m.key, state.nextCharId++);
  for (const m of members) {
    state.characters.push({
      id: ids.get(m.key)!,
      name: m.name,
      sex: m.sex,
      house,
      // Birthdays spread over the year; the age is reached within the first year.
      born: -m.age * 4 - (1 + Math.floor(rand() * 3)),
      died: null,
      fate: null,
      traits: [...m.traits],
      skills: { ...m.skills },
      parents: (m.parents ?? []).map((p) => ids.get(p)!),
      spouse: m.spouse ? ids.get(m.spouse)! : null,
      family: true,
      educated: m.educated,
      genes: randomGenes(rand),
    });
  }
  player(state).headId = ids.get(members[0].key)!;
}

export function yearlyDeathChance(c: Character, age: number): number {
  const band = DYNASTY.mortality.find((b) => age <= b.upTo) ?? DYNASTY.mortality[DYNASTY.mortality.length - 1];
  let chance = band.chance;
  for (const t of c.traits) chance *= TRAITS[t]?.mortality ?? 1;
  return chance;
}

/**
 * One season for the family: deaths, births, then birthdays (skills grow,
 * children come of age). Returns news lines for the season report.
 */
export function familySeason(state: GameState, rand: () => number): string[] {
  const news: string[] = [];
  if (player(state).headId === null) return news;

  // Robot bodies wear out; the undying do not die of age.
  for (const c of robotSeason(state, news)) {
    handleDeath(state, c, news);
    if (state.gameOver) return news;
  }

  // Deaths.
  for (const c of livingFamily(state)) {
    if (isRobot(c)) continue;
    const age = ageOf(c, state.turn);
    if (rand() < yearlyDeathChance(c, age) / 4) {
      c.died = state.turn;
      handleDeath(state, c, news);
      if (state.gameOver) return news;
    }
  }

  // Births to couples where the younger partner is of fertile age.
  const house = playerHouseId(state);
  for (const c of livingFamily(state)) {
    const spouse = charById(state, c.spouse);
    if (!spouse || spouse.died !== null || spouse.id < c.id) continue; // each couple once
    const younger = Math.min(ageOf(c, state.turn), ageOf(spouse, state.turn));
    if (younger < DYNASTY.adultAge || younger > DYNASTY.fertileUpTo) continue;
    const kids = state.characters.filter((k) => k.parents.includes(c.id) && k.parents.includes(spouse.id)).length;
    const chance = DYNASTY.birthChance * (kids >= DYNASTY.birthSlowdown ? DYNASTY.birthSlowFactor : 1);
    if (rand() < chance) {
      // Children carry the house name of whichever parent is of the blood.
      const blood = c.house === house ? c : spouse.house === house ? spouse : c;
      const child: Character = { ...makeChild(state, blood, blood === c ? spouse : c, house, rand), id: state.nextCharId++ };
      state.characters.push(child);
      const line = `${fullName(state, child)} was born to ${c.name} and ${spouse.name}.`;
      chronicle(state, line);
      news.push(line);
    }
  }

  // Birthdays.
  for (const c of livingFamily(state)) {
    if (state.turn <= c.born || (state.turn - c.born) % 4 !== 0) continue;
    const age = ageOf(c, state.turn);
    if (age > DYNASTY.adultAge && age <= DYNASTY.growthUntil && rand() < DYNASTY.growthChance) {
      const s = SKILLS[Math.floor(rand() * SKILLS.length)].id;
      c.skills[s] = Math.min(DYNASTY.maxSkill, c.skills[s] + 1);
    }
    if (age === DYNASTY.adultAge && !c.educated) queueEvent(state, 'education', { subjectId: c.id }, rand);
  }
  return news;
}
