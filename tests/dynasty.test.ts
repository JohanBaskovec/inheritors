import { describe, expect, test } from 'vitest';
import { DYNASTY } from '../src/data/dynasty';
import { EVENT_DEFS } from '../src/data/events';
import { buildCost } from '../src/sim/actions';
import { familySeason } from '../src/sim/dynasty';
import { choiceBlocked, handleDeath, queueEvent, resolveEvent } from '../src/sim/events';
import { ageOf, charById, findHeir, head, houseEffects } from '../src/sim/family';
import { newGame } from '../src/sim/mapgen';
import { createRng } from '../src/sim/rng';
import { migrate } from '../src/save/migrate';
import type { GameState } from '../src/sim/state';
import { endTurn } from '../src/sim/turn';

const byName = (s: GameState, name: string) => s.characters.find((c) => c.name === name && c.family)!;

describe('the family', () => {
  test('a new game starts with the founding family', () => {
    const s = newGame(5);
    expect(s.characters.filter((c) => c.family).map((c) => c.name)).toEqual(['Mara', 'Ilan', 'Tomas', 'Sela', 'Ivo']);
    expect(head(s)!.name).toBe('Mara');
    expect(ageOf(byName(s, 'Mara'), 0)).toBe(44);
    expect(ageOf(byName(s, 'Tomas'), 0)).toBe(15);
    // Tomas turns 16 within the first year.
    expect(ageOf(byName(s, 'Tomas'), 4)).toBe(16);
    expect(s.chronicle.length).toBe(1);
  });

  test('the eldest child inherits, and a dead eldest passes the claim to their children', () => {
    const s = newGame(5);
    const mara = byName(s, 'Mara');
    expect(findHeir(s, mara.id)!.name).toBe('Tomas');
    const tomas = byName(s, 'Tomas');
    tomas.died = 0;
    expect(findHeir(s, mara.id)!.name).toBe('Sela');
    s.characters.push({ ...structuredClone(tomas), id: 99, name: 'Petra', born: -10, died: null, parents: [tomas.id] });
    expect(findHeir(s, mara.id)!.name).toBe('Petra');
  });

  test("a head's death passes the house to the heir and asks about the dead", () => {
    const s = newGame(5);
    const mara = head(s)!;
    const before = structuredClone(s.houses);
    mara.died = s.turn;
    handleDeath(s, mara);
    expect(head(s)!.name).toBe('Tomas');
    const e = s.events.find((x) => x.defId === 'fate')!;
    expect(e.succession!.heirId).toBe(head(s)!.id);
    // A robot body is too dear at the start: it needs credits and machine parts.
    expect(e.choices[2].label).toMatch(/robot body, and keep/);
    expect(choiceBlocked(s, e.id, 2)).toMatch(/credits|parts/);
    // Houses react to the new head.
    const changed = Object.keys(before).some((h) => before[h].opinion !== s.houses[h].opinion);
    expect(changed || e.succession!.reactions.every((r) => r.delta === 0)).toBe(true);
  });

  test('uploading a mind costs credits and the ancestor advises the house', () => {
    let s = newGame(5);
    s.credits = 1000;
    const ilan = byName(s, 'Ilan');
    ilan.died = 0;
    handleDeath(s, ilan);
    const e = s.events.find((x) => x.defId === 'fate')!;
    const science = houseEffects(s).skills.science;
    const r = resolveEvent(s, e.id, 1);
    expect(r.ok).toBe(true);
    if (!r.ok) return;
    s = r.state;
    expect(s.credits).toBe(1000 - DYNASTY.uploadCost);
    expect(charById(s, ilan.id)!.fate).toBe('uploaded');
    expect(houseEffects(s).skills.science).toBe(science + Math.floor(5 * DYNASTY.advisorShare));
    expect(s.events.length).toBe(0);
  });

  test("an upload can't be paid for without the credits", () => {
    const s = newGame(5);
    s.credits = 10;
    const ilan = byName(s, 'Ilan');
    ilan.died = 0;
    handleDeath(s, ilan);
    const e = s.events.find((x) => x.defId === 'fate')!;
    expect(resolveEvent(s, e.id, 1).ok).toBe(false);
    expect(resolveEvent(s, e.id, 0).ok).toBe(true);
  });

  test('the line ends when the head dies with no heir', () => {
    const s = newGame(5);
    for (const c of s.characters) if (c.id !== s.headId) c.died = 0;
    const mara = head(s)!;
    mara.died = 0;
    handleDeath(s, mara);
    expect(s.gameOver).not.toBeNull();
    expect(endTurn(s)).toBe(s);
  });

  test("the head's skills lower building costs", () => {
    const s = newGame(5);
    const plain = buildCost({ ...s, headId: null }, 'smelter');
    head(s)!.skills.industry = 10;
    expect(buildCost(s, 'smelter')).toBeLessThan(plain);
  });

  test('children are born, grow up and are sent for schooling', () => {
    const s = newGame(5);
    const rand = createRng(11);
    for (let k = 0; k < 40 && !s.gameOver; k++) {
      s.turn += 1;
      familySeason(s, rand);
    }
    expect(s.events.some((e) => e.defId === 'education' && e.subjectId === byName(s, 'Tomas').id)).toBe(true);
    // A couple has children over ten years with these odds.
    const always = newGame(5);
    for (const c of always.characters) if (c.name === 'Ilan') c.born = always.characters[0].born; // same age
    byName(always, 'Mara').born = 0 - 30 * 4; // 30, fertile
    let born = 0;
    for (let k = 0; k < 40; k++) {
      always.turn += 1;
      born += familySeason(always, () => 0.01).filter((n) => n.includes('was born')).length;
    }
    expect(born).toBeGreaterThan(0);
  });

  test('a season with a family stays deterministic', () => {
    let a = newGame(9);
    let b = newGame(9);
    for (let k = 0; k < 12; k++) {
      a = endTurn(a);
      b = endTurn(b);
    }
    expect(a).toEqual(b);
  });

  test('a phase 1 save gets a family', () => {
    const v3 = structuredClone(newGame(5)) as Partial<GameState> & { version: number };
    v3.version = 3;
    for (const k of ['characters', 'headId', 'nextCharId', 'events', 'nextEventId', 'chronicle', 'gameOver'] as const) delete v3[k];
    const m = migrate(v3)!;
    expect(m.version).toBe(12);
    expect(head(m)!.name).toBe('Mara');
    expect(m.events).toEqual([]);
  });
});

describe('event cards', () => {
  test('every card can be drawn and every open choice taken', () => {
    let drawn = 0;
    for (let seed = 1; seed <= 30; seed++) {
      const s = newGame(seed);
      const rand = createRng(seed);
      // Give the cards something to work with: a grown child, friends and rivals.
      s.turn = 8;
      s.credits = 2000;
      s.houses.okafor.opinion = 20;
      s.houses.sato.opinion = -20;
      // A friendly clan and, where there is one, a hostile one.
      s.clans[0].opinion = 40;
      if (s.clans[1]) s.clans[1].opinion = -50;
      for (const def of EVENT_DEFS) {
        const ctx = def.pick ? def.pick(s, rand) : { subjectId: byName(s, 'Tomas').id };
        if (!ctx) continue;
        const e = queueEvent(s, def.id, ctx, rand);
        expect(e.choices.length).toBeGreaterThan(0);
        drawn++;
        e.choices.forEach((_, c) => {
          if (choiceBlocked(s, e.id, c)) return;
          const r = resolveEvent(s, e.id, c);
          expect(r.ok).toBe(true);
          if (r.ok) expect(r.state.events.some((x) => x.id === e.id)).toBe(false);
        });
      }
    }
    expect(drawn).toBeGreaterThan(EVENT_DEFS.length * 10);
  });
});
