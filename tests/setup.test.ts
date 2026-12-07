import { describe, expect, it } from 'vitest';
import { DYNASTY } from '../src/data/dynasty';
import { player } from '../src/sim/factions';
import { head, livingFamily } from '../src/sim/family';
import { founders, houseIdOf } from '../src/sim/houses';
import { newGame } from '../src/sim/mapgen';
import { endTurn } from '../src/sim/turn';

describe('a new campaign', () => {
  it('draws your house and four rivals from the seed, all different', () => {
    for (let seed = 1; seed <= 20; seed++) {
      const f = founders(seed);
      expect(founders(seed)).toEqual(f);
      expect(f.rivals).toHaveLength(4);
      const ids = [houseIdOf(f.player), ...f.rivals.map((r) => r.id)];
      expect(new Set(ids).size).toBe(5);
      expect(new Set(f.rivals.map((r) => r.color)).size).toBe(4);
      expect(new Set(f.rivals.map((r) => r.agenda)).size).toBe(4);
      for (const r of f.rivals) {
        expect(r.aggression).toBeGreaterThanOrEqual(0);
        expect(r.aggression).toBeLessThanOrEqual(1);
        expect(r.focus.length).toBeGreaterThan(0);
      }
    }
    const names = new Set(Array.from({ length: 10 }, (_, k) => founders(k + 1).player));
    expect(names.size).toBeGreaterThan(5);
  });

  it('seats the drawn houses and names your house and family after your line', () => {
    const s = newGame(9);
    const f = founders(9);
    expect(player(s).name).toBe(`House ${f.player}`);
    expect(s.playerId).toBe(houseIdOf(f.player));
    for (const r of f.rivals) {
      expect(s.factions[r.id].name).toBe(r.name);
      expect(s.houses[r.id]).toEqual({ opinion: 0 });
    }
    for (const c of livingFamily(s)) expect(c.house).toBe(s.playerId);
  });

  it('makes a random founding family: a married head in middle age and their children', () => {
    for (let seed = 1; seed <= 15; seed++) {
      const s = newGame(seed);
      const lead = head(s)!;
      const age = Math.floor((s.turn - lead.born) / 4);
      expect(age).toBeGreaterThanOrEqual(DYNASTY.founding.headAge[0]);
      expect(age).toBeLessThanOrEqual(DYNASTY.founding.headAge[1] + 1);
      const family = livingFamily(s);
      const spouse = family.find((c) => c.id === lead.spouse)!;
      expect(spouse.spouse).toBe(lead.id);
      const children = family.filter((c) => c.parents.includes(lead.id));
      expect(children.length).toBeGreaterThanOrEqual(DYNASTY.founding.children[0]);
      for (const c of children) expect(c.parents).toEqual([lead.id, spouse.id]);
      expect(new Set(family.map((c) => c.name)).size).toBe(family.length);
    }
  });

  it('has no last turn and no credits goal', () => {
    let s = newGame(4);
    player(s).credits = 100000;
    for (let k = 0; k < 3; k++) s = endTurn(s);
    expect(s.goalReachedTurn).toBeNull();
    expect(s.gameOver).toBeNull();
  });
});
