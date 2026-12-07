import { houseMatch, makeDeal } from './diplomacy';
import { player } from './factions';
import { isRobot, robotSeason } from './undying';
import { DYNASTY, type StartingMember } from '../data/dynasty';
import { NAMES } from '../data/names';
import { RANDOM_TRAITS, SKILLS, TRAITS, type SkillId } from '../data/traits';
import { handleDeath, queueEvent } from './events';
import { ageOf, charById, chronicle, findHeir, fullName, livingFamily } from './family';
import { addTrait, makeChild, makePerson, makeSuitor, randomBelief, randomGenes } from './people';
import { POLITICS } from '../data/politics';
import { TEMPER } from '../data/houses';
import { affinity, beliefOf, temperAggression, temperCunning, temperWord } from './temper';
import type { Character, GameState } from './state';

/**
 * A founding family at random: a head in middle age with two traits and one
 * strong skill, a spouse, and a few children. Names don't repeat.
 */
export function randomFamily(rand: () => number, belief?: string): StartingMember[] {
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
  const headBelief = belief ?? randomBelief(rand);
  const spouseBelief = rand() < 0.6 ? headBelief : randomBelief(rand);
  const headAge = between(F.headAge);
  const spouseAge = Math.max(DYNASTY.adultAge + 10, headAge - F.spouseGap + int(F.spouseGap * 2 + 1));
  const members: StartingMember[] = [
    { key: 'head', name: name(headSex), sex: headSex, age: headAge, traits: traits(2), skills: skills(headAge, F.headFocus), spouse: 'spouse', educated: true, belief: headBelief },
    { key: 'spouse', name: name(headSex === 'f' ? 'm' : 'f'), sex: headSex === 'f' ? 'm' : 'f', age: spouseAge, traits: traits(2), skills: skills(spouseAge), spouse: 'head', educated: true, belief: spouseBelief },
  ];
  const youngest = Math.min(headAge, spouseAge) - 20;
  const ages = Array.from({ length: between(F.children) }, () => Math.min(youngest, between(F.childAge))).sort((a, b) => b - a);
  ages.forEach((age, k) => {
    const sex = rand() < 0.5 ? 'f' : 'm';
    const r = rand();
    const childBelief = r < TEMPER.fromBlood ? headBelief : r < TEMPER.fromBlood + TEMPER.fromOther ? spouseBelief : randomBelief(rand);
    members.push({ key: `child${k}`, name: name(sex), sex, age, traits: traits(rand() < 0.5 ? 1 : 0), skills: skills(age), parents: ['head', 'spouse'], educated: age >= DYNASTY.adultAge, belief: childBelief });
  });
  return members;
}

/** Seats a founding family as a house's household; its first member heads the house. */
export function newFamily(state: GameState, rand: () => number, members: StartingMember[] = randomFamily(rand), fid: string = state.playerId) {
  const house = fid;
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
      household: fid,
      belief: m.belief ?? randomBelief(rand),
      educated: m.educated,
      genes: randomGenes(rand),
    });
  }
  state.factions[fid].headId = ids.get(members[0].key)!;
}

export function yearlyDeathChance(c: Character, age: number): number {
  const band = DYNASTY.mortality.find((b) => age <= b.upTo) ?? DYNASTY.mortality[DYNASTY.mortality.length - 1];
  let chance = band.chance;
  for (const t of c.traits) chance *= TRAITS[t]?.mortality ?? 1;
  return chance;
}

/**
 * One season for your family: deaths, births, then birthdays (skills grow,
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
    if (rand() < yearlyDeathChance(c, ageOf(c, state.turn)) / 4) {
      c.died = state.turn;
      handleDeath(state, c, news);
      if (state.gameOver) return news;
    }
  }
  births(state, state.playerId, rand, news);
  const ai = player(state).ai;
  for (const c of birthdays(state, state.playerId, rand)) {
    if (!ai) {
      queueEvent(state, 'education', { subjectId: c.id }, rand);
      continue;
    }
    // Played by the computer, your house schools and marries its children as the others do.
    c.educated = true;
    const sk = SKILLS[Math.floor(rand() * SKILLS.length)].id;
    c.skills[sk] = Math.min(DYNASTY.maxSkill, c.skills[sk] + DYNASTY.rivalSchooling);
  }
  if (ai) matches(state, state.playerId, rand);
  return news;
}

/** Couples of a household where the younger partner is of fertile age may have a child. */
export function births(state: GameState, fid: string, rand: () => number, news: string[]) {
  for (const c of livingFamily(state, fid)) {
    const spouse = charById(state, c.spouse);
    if (!spouse || spouse.died !== null || (spouse.household === fid && spouse.id < c.id)) continue; // each couple once
    const younger = Math.min(ageOf(c, state.turn), ageOf(spouse, state.turn));
    if (younger < DYNASTY.adultAge || younger > DYNASTY.fertileUpTo) continue;
    const kids = state.characters.filter((k) => k.parents.includes(c.id) && k.parents.includes(spouse.id)).length;
    const chance = DYNASTY.birthChance * (kids >= DYNASTY.birthSlowdown ? DYNASTY.birthSlowFactor : 1);
    if (rand() < chance) {
      // Children carry the house name of whichever parent is of the blood.
      const blood = c.house === fid ? c : spouse.house === fid ? spouse : c;
      const child: Character = { ...makeChild(state, blood, blood === c ? spouse : c, fid, rand), id: state.nextCharId++, household: fid };
      state.characters.push(child);
      const line = `${fullName(state, child)} was born to ${c.name} and ${spouse.name}.`;
      if (fid === state.playerId) chronicle(state, line);
      news.push(line);
    }
  }
}

/** Birthdays: skills grow; returns those who came of age without schooling. */
export function birthdays(state: GameState, fid: string, rand: () => number): Character[] {
  const grown: Character[] = [];
  for (const c of livingFamily(state, fid)) {
    if (state.turn <= c.born || (state.turn - c.born) % 4 !== 0) continue;
    const age = ageOf(c, state.turn);
    if (age > DYNASTY.adultAge && age <= DYNASTY.growthUntil && rand() < DYNASTY.growthChance) {
      const s = SKILLS[Math.floor(rand() * SKILLS.length)].id;
      c.skills[s] = Math.min(DYNASTY.maxSkill, c.skills[s] + 1);
    }
    if (age === DYNASTY.adultAge && !c.educated) grown.push(c);
  }
  return grown;
}

/**
 * One season for a rival house's family: deaths and succession, births,
 * schooling, and matches for its unmarried children. Returns news lines.
 */
export function rivalFamilySeason(state: GameState, fid: string, rand: () => number): string[] {
  const news: string[] = [];
  const f = state.factions[fid];
  if (!f || f.headId === null) return news;
  for (const c of livingFamily(state, fid)) {
    if (rand() < yearlyDeathChance(c, ageOf(c, state.turn)) / 4) {
      c.died = state.turn;
      if (c.id === f.headId) news.push(succeed(state, fid, c, rand));
    }
  }
  births(state, fid, rand, []);
  for (const c of birthdays(state, fid, rand)) {
    // Schooled at home, in what the house prizes.
    c.educated = true;
    const s = SKILLS[Math.floor(rand() * SKILLS.length)].id;
    c.skills[s] = Math.min(DYNASTY.maxSkill, c.skills[s] + DYNASTY.rivalSchooling);
  }
  matches(state, fid, rand);
  return news;
}

/**
 * A rival house's head has died (`dead`, already marked): the heir by blood
 * takes over, or a cousin if the line is empty. The house now acts as the
 * new head does. Returns the news line.
 */
export function succeed(state: GameState, fid: string, dead: Character, rand: () => number): string {
  const f = state.factions[fid];
  let heir = findHeir(state, dead.id);
  if (!heir) {
    heir = { ...makePerson(state, fid, 25 + Math.floor(rand() * 20), rand), id: state.nextCharId++, household: fid };
    heir.educated = true;
    state.characters.push(heir);
  }
  f.headId = heir.id;
  const before = beliefOf(dead);
  const now = beliefOf(heir);
  // A house's memory of you fades with the head who held it, and the new head's beliefs colour it.
  const o = state.houses[fid];
  if (o) {
    const yours = charById(state, state.factions[state.playerId]?.headId ?? null);
    const lean = affinity(heir.belief, yours?.belief);
    o.opinion = Math.round(o.opinion * POLITICS.rivals.opinionKeptOnSuccession) + (lean > 0 ? TEMPER.sharedBelief : lean < 0 ? TEMPER.opposedBelief : 0);
    o.opinion = Math.max(-100, Math.min(100, o.opinion));
  }
  const temper = temperWord(temperAggression(heir), temperCunning(heir));
  const turn = before.id === now.id ? `${heir.name} keeps to the ${now.name.toLowerCase()}` : `${heir.name} is of the ${now.name.toLowerCase()}, not the ${before.name.toLowerCase()}`;
  const line = `${fullName(state, dead)} of ${f.name} died at ${ageOf(dead, state.turn)}. ${fullName(state, heir)} leads the house now: ${turn}, ${temper}.`;
  chronicle(state, line);
  return line;
}

/** Grown children of the blood marry, mostly into the colony's notable families, now and then into a friendly house's. */
function matches(state: GameState, fid: string, rand: () => number) {
  for (const c of livingFamily(state, fid)) {
    const age = ageOf(c, state.turn);
    if (c.house !== fid || age < DYNASTY.adultAge + 2 || age > 45 || (c.spouse !== null && charById(state, c.spouse)?.died === null)) continue;
    if (rand() >= DYNASTY.rivalMatchChance) continue;
    // Now and then a match with a friendly house's family, binding the houses.
    const match = houseMatch(state, fid, c, rand);
    if (match) {
      makeDeal(state, fid, match.household!, { kind: 'marriage', who: c.id, spouse: match.id });
      continue;
    }
    const spouse: Character = { ...makeSuitor(state, c, 'colony', rand), id: state.nextCharId++, household: fid, spouse: c.id };
    spouse.sex = c.sex === 'f' ? 'm' : 'f';
    state.characters.push(spouse);
    c.spouse = spouse.id;
  }
}
