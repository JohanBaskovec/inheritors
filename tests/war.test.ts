import { describe, expect, test } from 'vitest';
import { WAR } from '../src/data/war';
import { applyEffects } from '../src/sim/effects';
import { head } from '../src/sim/family';
import { newGame } from '../src/sim/mapgen';
import { makeSuitor } from '../src/sim/people';
import { createRng } from '../src/sim/rng';
import { influenceIncome } from '../src/sim/rivals';
import type { GameState } from '../src/sim/state';
import {
  besiege,
  canDeclareWar,
  declareWar,
  disband,
  makePeace,
  peaceTerms,
  recruit,
  setCommander,
  warSeason,
  warWith,
} from '../src/sim/war';

function ok(r: { ok: true; state: GameState } | { ok: false; error: string }): GameState {
  if (!r.ok) throw new Error(r.error);
  return r.state;
}

function game(): GameState {
  const s = newGame(4);
  s.credits = 5000;
  s.population = 40;
  return s;
}

describe('armies', () => {
  test('troops come from colonists and go back to them', () => {
    let s = game();
    s = ok(recruit(s, 5));
    expect(s.army.troops).toBe(5);
    expect(s.population).toBe(35);
    expect(s.credits).toBe(5000 - 5 * WAR.troopCredits);
    s = ok(disband(s, 'troops', 2));
    expect(s.population).toBe(37);
  });

  test('unpaid troops go home', () => {
    const s = game();
    s.army.troops = 10;
    s.credits = 6;
    warSeason(s, createRng(1));
    expect(s.army.troops).toBeLessThan(10);
    expect(s.credits).toBe(0);
  });
});

describe('declaring war', () => {
  test('needs a claim while the law allows only wars on claims', () => {
    const s = game();
    expect(canDeclareWar(s, 'demir')).toMatch(/claim/);
    s.claims.push('demir');
    const w = ok(declareWar(s, 'demir'));
    expect(warWith(w, 'demir')).toBeTruthy();
    expect(w.claims).not.toContain('demir');
    expect(w.houses.demir.opinion).toBeLessThanOrEqual(WAR.warOpinion);
  });

  test('under open war law a war without a claim costs influence and goodwill', () => {
    const s = game();
    s.laws.war = 'open';
    s.influence = 30;
    const w = ok(declareWar(s, 'sato'));
    expect(w.influence).toBe(30 - WAR.noClaimInfluence);
    expect(w.houses.okafor.opinion).toBe(s.houses.okafor.opinion + WAR.noClaimOpinion);
  });

  test('marrying into a house gives a claim on it', () => {
    const s = game();
    const tomas = s.characters.find((c) => c.name === 'Tomas')!;
    applyEffects(s, [{ kind: 'marry', who: tomas.id, spouse: makeSuitor(s, tomas, 'lindqvist', createRng(2)) }]);
    expect(s.claims).toContain('lindqvist');
  });
});

describe('sieges and raids', () => {
  test('a strong army takes a holding, then the hall', () => {
    let s = game();
    s.claims.push('okafor');
    s = ok(declareWar(s, 'okafor'));
    s.rivals.okafor.troops = 0; // undefended
    s = ok(recruit(s, 10));
    const r = s.rivals.okafor;
    const [hall, ...others] = r.holdings;
    const target = others[0] ?? hall;
    const credits = s.credits;
    s = ok(besiege(s, target.index));
    for (let k = 0; k < 3 && s.tiles[target.index].owner; k++) warSeason(s, createRng(k));
    expect(s.tiles[target.index].owner).toBeNull();
    expect(s.tiles[target.index].building).toBe(target.kind);
    expect(s.army.target).toBeNull();
    expect(s.credits).toBeGreaterThan(credits - 3 * 10 * WAR.troopUpkeep); // loot covers upkeep
    const income = influenceIncome(s);
    s = ok(besiege(s, hall.index));
    for (let k = 0; k < 4 && s.tiles[hall.index].owner; k++) warSeason(s, createRng(10 + k));
    expect(s.tiles[hall.index].building).toBe('hall');
    expect(influenceIncome(s)).toBe(income + 1);
    expect(warWith(s, 'okafor')!.score).toBeGreaterThan(50);
  });

  test('an undefended colony loses buildings to raids', () => {
    let s = game();
    s.claims.push('demir');
    s = ok(declareWar(s, 'demir'));
    s.rivals.demir.troops = 30;
    const before = s.tiles.filter((t) => t.building).length;
    for (let k = 0; k < 6; k++) warSeason(s, createRng(k));
    expect(s.tiles.filter((t) => t.building).length).toBeLessThan(before);
    expect(warWith(s, 'demir')!.score).toBeLessThan(0);
  });

  test('a commander can fall, and a fallen head passes the house on', () => {
    let s = game();
    s.claims.push('okafor');
    s = ok(declareWar(s, 'okafor'));
    s = ok(recruit(s, 3));
    s = ok(setCommander(s, s.headId));
    s.rivals.okafor.troops = 200; // hopeless
    const mara = s.headId;
    s = ok(besiege(s, s.rivals.okafor.holdings[0].index));
    for (let k = 0; k < 60 && s.headId === mara && s.army.troops > 0; k++) {
      s.army.troops = 3;
      s.rivals.okafor.troops = 200;
      s.events = [];
      warSeason(s, createRng(100 + k));
    }
    expect(s.headId).not.toBe(mara);
    expect(head(s)!.name).toBe('Tomas');
  });
});

describe('peace', () => {
  test('terms follow the war score', () => {
    let s = game();
    s.claims.push('sato');
    s = ok(declareWar(s, 'sato'));
    warWith(s, 'sato')!.score = -30;
    expect(peaceTerms(s, 'sato')!.white).toBe(false);
    expect(makePeace(s, 'sato', 'white').ok).toBe(false);
    const yielded = ok(makePeace(s, 'sato', 'yield'));
    expect(yielded.credits).toBe(5000 - WAR.demandTribute);
    expect(yielded.wars.length).toBe(0);
    expect(yielded.truces.sato).toBe(s.turn + WAR.truceSeasons);
    warWith(s, 'sato')!.score = 60;
    const won = ok(makePeace(s, 'sato', 'tribute'));
    expect(won.credits).toBeGreaterThan(5000);
    expect(canDeclareWar(won, 'sato')).toMatch(/Truce/);
  });

  test('a hostile, stronger house with a grievance declares war', () => {
    const s = game();
    s.grievances.push('demir');
    s.houses.demir.opinion = -80;
    s.rivals.demir.troops = 40;
    for (let k = 0; k < 20 && !warWith(s, 'demir'); k++) warSeason(s, createRng(k));
    expect(warWith(s, 'demir')!.attacker).toBe('demir');
    expect(s.events.some((e) => e.defId === 'war')).toBe(true);
    expect(s.grievances).not.toContain('demir');
  });

  test('no war comes to a colony nobody hates', () => {
    const s = newGame(7);
    for (let k = 0; k < 40; k++) warSeason(s, createRng(k));
    expect(s.wars.length).toBe(0);
  });
});
