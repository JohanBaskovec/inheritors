import { describe, expect, it } from 'vitest';
import { BUILDINGS, type BuildingId } from '../src/data/buildings';
import { COURT } from '../src/data/court';
import {
  appoint,
  candidates,
  canAppoint,
  courtSeason,
  courtiers,
  dismiss,
  fairWage,
  seekers,
  wageOf,
} from '../src/sim/court';
import { player } from '../src/sim/factions';
import { head, houseEffects, livingFamily } from '../src/sim/family';
import { sees } from '../src/sim/fog';
import { claimPrice } from '../src/sim/land';
import { recipeAt } from '../src/sim/recipe';
import { opinion } from '../src/sim/relations';
import { createRng } from '../src/sim/rng';
import { schemeOdds } from '../src/sim/schemes';
import type { Character, GameState } from '../src/sim/state';
import { leader } from '../src/sim/temper';
import { endTurn } from '../src/sim/turn';
import { classicGame } from './helpers';

function rich(seed = 4): GameState {
  const s = classicGame(seed);
  player(s).credits = 5000;
  return s;
}

/** A seeker made to order. */
function notable(s: GameState, skills: Partial<Character['skills']>, traits: string[] = []): Character {
  const c = seekers(s)[0];
  Object.assign(c.skills, { industry: 2, trade: 2, diplomacy: 2, war: 2, science: 2, intrigue: 2 }, skills);
  c.traits = traits;
  return c;
}

function ok(r: ReturnType<typeof appoint>): GameState {
  if (!r.ok) throw new Error(r.error);
  return r.state;
}

describe('the court', () => {
  it('notables come forward at the start, and the family can serve too', () => {
    const s = rich();
    expect(seekers(s).length).toBe(COURT.seekers);
    const free = candidates(s, s.playerId);
    expect(free.some((c) => c.household === s.playerId)).toBe(true);
    expect(free.some((c) => c.id === head(s)!.id)).toBe(false);
  });

  it('a minister runs an area in place of a weak head', () => {
    let s = rich();
    head(s)!.skills.trade = 3;
    head(s)!.traits = [];
    const before = houseEffects(s).skills.trade;
    const c = notable(s, { trade: 15 });
    s = ok(appoint(s, c.id, { kind: 'minister', area: 'trade' }));
    expect(houseEffects(s).skills.trade).toBe(15 + Math.floor(before / 3));
    expect(houseEffects(s).sellFactor).toBeGreaterThan(houseEffects(classicGame(4)).sellFactor - 0.001);
    // One minister to an area.
    const other = seekers(s)[0];
    expect(canAppoint(s, s.playerId, other.id, { kind: 'minister', area: 'trade' })).toMatch(/holds that post/);
  });

  it('notables are paid each season; family serve for nothing', () => {
    let s = rich();
    const c = notable(s, { industry: 12 });
    s = ok(appoint(s, c.id, { kind: 'minister', area: 'industry' }));
    const kin = livingFamily(s).find((k) => k.id !== head(s)!.id && candidates(s, s.playerId).includes(k))!;
    s = ok(appoint(s, kin.id, { kind: 'minister', area: 'science' }));
    const paid = courtiers(s, s.playerId);
    expect(paid.length).toBe(2);
    expect(wageOf(paid.find((x) => x.id === kin.id)!, s.playerId)).toBe(0);
    const wage = fairWage(paid.find((x) => x.id === c.id)!);
    expect(wage).toBeGreaterThan(0);
    const credits = player(s).credits;
    const news = courtSeason(s, createRng(1));
    expect(player(s).credits).toBe(credits - wage);
    expect(news.join(' ')).toMatch(new RegExp(`paid your court ${wage}`));
  });

  it('a director gets more out of a building with a smaller crew', () => {
    let s = rich();
    const i = s.tiles.findIndex((t) => t.owner === s.playerId && t.building && t.building !== 'hall');
    const kind = (Object.keys(BUILDINGS) as BuildingId[]).find((b) => BUILDINGS[b].crew >= 2 && Object.keys(BUILDINGS[b].outputs).length)!;
    s.tiles[i].building = kind;
    s.tiles[i].tier = 'manual';
    const before = recipeAt(s, i);
    const c = notable(s, { industry: 15 });
    s = ok(appoint(s, c.id, { kind: 'director', index: i }));
    const after = recipeAt(s, i);
    expect(after.crew).toBe(before.crew - 1);
    for (const [r, n] of Object.entries(before.outputs)) expect(after.outputs[r as keyof typeof after.outputs]).toBeGreaterThan(n!);
  });

  it('a governor halves the price per hex of claims near the outpost', () => {
    let s = rich();
    // An outpost far out, and a hex near it.
    const cap = player(s).capital;
    const i = s.tiles.findIndex((t, k) => !t.owner && !t.building && Math.abs(k - cap) > 6 * s.width);
    s.tiles[i].owner = s.playerId;
    s.tiles[i].building = 'outpost';
    const near = s.tiles.findIndex((t, k) => !t.owner && k !== i && Math.abs(k - (i + 3)) < 1);
    const before = claimPrice(s, near, s.playerId);
    const c = notable(s, { diplomacy: 10 });
    s = ok(appoint(s, c.id, { kind: 'governor', index: i }));
    expect(claimPrice(s, near, s.playerId)).toBeLessThan(before);
  });

  it('an envoy warms the house they are sent to', () => {
    let s = rich();
    s.houses.okafor.opinion = -20;
    const c = notable(s, { diplomacy: 14 });
    s = ok(appoint(s, c.id, { kind: 'envoy', target: 'okafor' }));
    for (let k = 0; k < 4; k++) courtSeason(s, createRng(k));
    expect(opinion(s, 'okafor', s.playerId)).toBeGreaterThan(-20 + 4 * 2);
  });

  it('a spy sees around the seat they are planted at and helps schemes against it, and may be caught', () => {
    let s = rich();
    const seat = s.factions.demir.capital;
    expect(sees(s, seat, s.playerId)).toBe(false);
    const odds = schemeOdds(s, 'sabotage', 'demir').success;
    const c = notable(s, { intrigue: 14 });
    s = ok(appoint(s, c.id, { kind: 'spy', target: 'demir' }));
    expect(sees(s, seat, s.playerId)).toBe(true);
    expect(schemeOdds(s, 'sabotage', 'demir').success).toBeGreaterThan(odds);
    // Sooner or later the spy is caught: the house is angered and has a grievance.
    const before = s.houses.demir.opinion;
    let k = 0;
    while (courtiers(s, s.playerId).length && k < 400) courtSeason(s, createRng(1000 + k++));
    expect(k).toBeLessThan(400);
    expect(s.houses.demir.opinion).toBeLessThan(before);
    expect(s.grievances).toContain('demir');
  });

  it('an underpaid courtier under a harsh head grows disloyal and walks out', () => {
    let s = rich();
    const h = head(s)!;
    h.traits = ['paranoid', 'ruthless'];
    h.skills.diplomacy = 0;
    const c = notable(s, { trade: 12 }, ['ambitious', 'greedy']);
    s = ok(appoint(s, c.id, { kind: 'minister', area: 'trade' }));
    const courtier = courtiers(s, s.playerId)[0];
    courtier.wage = 2;
    let k = 0;
    while (courtiers(s, s.playerId).length && k < 200) {
      s.events = [];
      courtSeason(s, createRng(k++));
    }
    expect(courtiers(s, s.playerId).length).toBe(0);
    // Back among the seekers, until they give up.
    expect(seekers(s).some((x) => x.id === courtier.id) || !s.characters.some((x) => x.id === courtier.id && x.employer)).toBe(true);
  });

  it('a family member who comes to lead the house gives up their post', () => {
    let s = rich();
    const kin = livingFamily(s).find((k) => k.id !== head(s)!.id && candidates(s, s.playerId).includes(k))!;
    s = ok(appoint(s, kin.id, { kind: 'minister', area: 'war' }));
    player(s).headId = kin.id;
    courtSeason(s, createRng(1));
    expect(courtiers(s, s.playerId).length).toBe(0);
    expect(s.characters.find((c) => c.id === kin.id)!.post).toBeUndefined();
  });

  it('dismissing a notable sends them back to the seekers', () => {
    let s = rich();
    const c = notable(s, { science: 12 });
    s = ok(appoint(s, c.id, { kind: 'minister', area: 'science' }));
    s = ok(dismiss(s, c.id));
    expect(courtiers(s, s.playerId).length).toBe(0);
    expect(seekers(s).some((x) => x.id === c.id)).toBe(true);
  });

  it('the computer’s houses keep courts of their own', () => {
    let s = classicGame(3);
    for (let k = 0; k < 30; k++) s = endTurn(s);
    const houses = ['okafor', 'lindqvist', 'sato', 'demir'].filter((id) => leader(s, id));
    const sizes = houses.map((id) => courtiers(s, id).length);
    expect(sizes.reduce((a, b) => a + b, 0)).toBeGreaterThan(4);
    // The pool of notables stays about the same size: the forgotten don't pile up.
    expect(seekers(s).length).toBeLessThanOrEqual(COURT.seekers);
  });
});
