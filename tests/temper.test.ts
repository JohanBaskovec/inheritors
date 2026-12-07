import { describe, expect, it } from 'vitest';
import { AGENDA_BY_ID } from '../src/data/houses';
import { childrenOf, findHeir, livingFamily } from '../src/sim/family';
import { rivalSeason } from '../src/sim/rivals';
import { createRng } from '../src/sim/rng';
import { schemeOdds } from '../src/sim/schemes';
import { affinity, agendaOf, aggression, cunning, leader } from '../src/sim/temper';
import { focusOf } from '../src/sim/ai';
import { newGame } from '../src/sim/mapgen';
import { classicGame } from './helpers';

describe('leaders make the faction', () => {
  it('every rival house lands with a whole family, its head holding the founding belief', () => {
    const s = classicGame(3);
    for (const id of ['okafor', 'lindqvist', 'sato', 'demir']) {
      const family = livingFamily(s, id);
      const head = leader(s, id)!;
      expect(family.length).toBeGreaterThanOrEqual(4);
      expect(family.every((c) => c.household === id)).toBe(true);
      expect(head.spouse).not.toBeNull();
      expect(childrenOf(s, head.id).length).toBeGreaterThanOrEqual(2);
      expect(head.belief).toBe(s.houseDefs.find((d) => d.id === id)!.belief);
      expect(findHeir(s, head.id)).not.toBeNull();
    }
  });

  it('your founding head holds a belief none of the rivals founded on', () => {
    for (let seed = 1; seed <= 10; seed++) {
      const s = newGame(seed);
      const yours = leader(s, s.playerId)!.belief;
      expect(AGENDA_BY_ID[yours!]).toBeDefined();
      expect(s.houseDefs.map((d) => d.belief)).not.toContain(yours);
    }
  });

  it("a house stands for its head's belief: change the head's mind and the house follows", () => {
    const s = classicGame(3);
    expect(agendaOf(s, 'okafor').id).toBe('industrialists');
    expect(focusOf(s, 'okafor')).toEqual(['alloy', 'parts']);
    leader(s, 'okafor')!.belief = 'stewards';
    expect(agendaOf(s, 'okafor').id).toBe('stewards');
    expect(focusOf(s, 'okafor')).toEqual(['food', 'alloy']);
  });

  it('a ruthless, warlike head arms the house; a kind, content one does not', () => {
    const s = classicGame(3);
    const head = leader(s, 'sato')!;
    head.traits = ['kind', 'content'];
    head.skills.war = 1;
    const calm = aggression(s, 'sato');
    head.traits = ['ruthless', 'ambitious'];
    head.skills.war = 15;
    expect(aggression(s, 'sato')).toBeGreaterThan(calm + 0.4);
  });

  it('an intriguing head makes the house cunning, and harder to scheme against', () => {
    const s = classicGame(3);
    const head = leader(s, 'demir')!;
    head.traits = [];
    head.skills.intrigue = 0;
    const open = cunning(s, 'demir');
    const odds = schemeOdds(s, 'sabotage', 'demir').success;
    head.traits = ['shrewd', 'paranoid'];
    head.skills.intrigue = 16;
    expect(cunning(s, 'demir')).toBeGreaterThan(open + 0.4);
    expect(schemeOdds(s, 'sabotage', 'demir').success).toBeLessThan(odds);
  });

  it('beliefs sit together or against each other', () => {
    expect(affinity('stewards', 'stewards')).toBe(1);
    expect(affinity('stewards', 'industrialists')).toBe(-1);
    expect(affinity('industrialists', 'stewards')).toBe(-1);
    expect(affinity('merchants', 'technocrats')).toBe(0);
  });

  it('when a rival head dies the heir leads, the house acts as the heir does, and the report says so', () => {
    const s = classicGame(5);
    const old = leader(s, 'demir')!;
    const heir = findHeir(s, old.id)!;
    heir.belief = 'merchants';
    old.born = -400;
    old.traits = [];
    let news: string[] = [];
    for (let k = 0; k < 200 && s.factions.demir.headId === old.id; k++) news = rivalSeason(s, createRng(k));
    expect(s.factions.demir.headId).toBe(heir.id);
    expect(agendaOf(s, 'demir').id).toBe('merchants');
    expect(news.join(' ')).toMatch(/of the merchants, not the militarists/);
  });

  it('rival families grow: children are born, schooled and married over the years', () => {
    const s = classicGame(6);
    const start = s.characters.filter((c) => c.household === 'okafor').length;
    for (let k = 0; k < 120; k++) {
      s.turn = k;
      rivalSeason(s, createRng(1000 + k));
    }
    const all = s.characters.filter((c) => c.household === 'okafor');
    expect(all.length).toBeGreaterThan(start);
    expect(all.some((c) => c.born > 0)).toBe(true);
    expect(livingFamily(s, 'okafor').length).toBeGreaterThan(0);
    expect(s.factions.okafor.headId).not.toBeNull();
  });

  it("children mostly take the belief of the parent of the blood", () => {
    let same = 0;
    let total = 0;
    for (const seed of [1, 2, 3, 4, 5, 6, 7, 8]) {
      const s = classicGame(seed);
      for (let k = 0; k < 160; k++) {
        s.turn = k;
        rivalSeason(s, createRng(seed * 1000 + k));
      }
      for (const c of s.characters) {
        if (c.born <= 0 || !c.household || c.household === s.playerId) continue;
        const blood = c.parents.map((p) => s.characters.find((x) => x.id === p)!).find((p) => p.house === c.house);
        if (!blood) continue;
        total++;
        if (blood.belief === c.belief) same++;
      }
    }
    expect(total).toBeGreaterThan(20);
    expect(same / total).toBeGreaterThan(0.6);
    expect(same / total).toBeLessThan(0.95);
  });
});
