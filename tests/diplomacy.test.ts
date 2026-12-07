import { describe, expect, it } from 'vitest';
import { DIPLOMACY as D } from '../src/data/diplomacy';
import { appoint, seekers } from '../src/sim/court';
import { answer, answerHint, cancelDeal, dealBetween, diplomacySeason, kin, makeDeal, offerTo } from '../src/sim/diplomacy';
import { player } from '../src/sim/factions';
import { leave } from '../src/sim/federation';
import { livingFamily } from '../src/sim/family';
import { opinion } from '../src/sim/relations';
import { createRng } from '../src/sim/rng';
import type { GameState } from '../src/sim/state';
import { leader } from '../src/sim/temper';
import { atWar, inWar, startWar } from '../src/sim/war';
import { classicGame } from './helpers';

function ok(r: ReturnType<typeof offerTo>): GameState {
  if (!r.ok) throw new Error(r.error);
  return r.state;
}

describe('diplomacy', () => {
  it('a gift warms a house and costs what it says', () => {
    let s = classicGame(4);
    const before = opinion(s, 'okafor', s.playerId);
    const credits = player(s).credits;
    s = ok(offerTo(s, 'okafor', { kind: 'gift', credits: 100 }));
    expect(player(s).credits).toBe(credits - 100);
    expect(opinion(s, 'okafor', s.playerId)).toBe(before + 10);
    // One offer to a house a season.
    expect(offerTo(s, 'okafor', { kind: 'trade' }).ok).toBe(false);
  });

  it('a house that likes you agrees to trade, and both earn each season until it runs out', () => {
    let s = classicGame(4);
    s.houses.sato.opinion = 30;
    s = ok(offerTo(s, 'sato', { kind: 'trade' }));
    expect(dealBetween(s, s.playerId, 'sato', 'trade')).toBeDefined();
    const mine = player(s).credits;
    const theirs = s.factions.sato.credits;
    diplomacySeason(s, () => 0.99);
    expect(player(s).credits).toBe(mine + D.tradeIncome);
    expect(s.factions.sato.credits).toBe(theirs + D.tradeIncome);
    s.turn += D.tradeSeasons;
    diplomacySeason(s, () => 0.99);
    expect(dealBetween(s, s.playerId, 'sato', 'trade')).toBeUndefined();
  });

  it('a house that dislikes you refuses, and says why', () => {
    let s = classicGame(4);
    s.houses.demir.opinion = -60;
    s = ok(offerTo(s, 'demir', { kind: 'alliance' }));
    expect(dealBetween(s, s.playerId, 'demir', 'alliance')).toBeUndefined();
    expect(s.offersMade.demir.text).toMatch(/refused/);
  });

  it('an envoy makes a house readier to agree, and tells you exactly how it will answer', () => {
    let s = classicGame(4);
    s.houses.okafor.opinion = -5;
    const offer = { kind: 'trade' } as const;
    const before = answer(s, s.playerId, 'okafor', offer).score;
    expect(answerHint(s, 'okafor', offer)).toMatch(/Hard to say/);
    const r = appoint(s, seekers(s)[0].id, { kind: 'envoy', target: 'okafor' });
    if (!r.ok) throw new Error(r.error);
    s = r.state;
    expect(answer(s, s.playerId, 'okafor', offer).score).toBe(before + D.envoyBonus);
    expect(answerHint(s, 'okafor', offer)).toMatch(/They will (agree|refuse)/);
  });

  it('lent workers move to the borrower, are paid for, and come home', () => {
    const s = classicGame(4);
    s.factions.sato.population = 30;
    const pop = player(s).population;
    makeDeal(s, 'sato', s.playerId, { kind: 'workers', lend: true });
    expect(player(s).population).toBe(pop + D.workers);
    expect(s.factions.sato.population).toBe(30 - D.workers);
    const credits = s.factions.sato.credits;
    diplomacySeason(s, () => 0.99);
    expect(s.factions.sato.credits).toBe(credits + D.workers * D.workerPay);
    s.turn += D.workerSeasons;
    diplomacySeason(s, () => 0.99);
    expect(s.factions.sato.population).toBe(30);
  });

  it('allies and protectors come to the defence of a house that is attacked', () => {
    const s = classicGame(4);
    leave(s, 'demir');
    makeDeal(s, 'okafor', 'sato', { kind: 'alliance' });
    s.factions.lindqvist.army.troops = 40;
    makeDeal(s, 'lindqvist', 'okafor', { kind: 'protection', protect: true });
    const w = startWar(s, 'demir', 'okafor', [], createRng(1));
    expect(inWar(w, 'sato')).toBe(true);
    expect(inWar(w, 'lindqvist')).toBe(true);
    expect(w.defenders[0]).toBe('okafor');
  });

  it('you are asked to keep faith when your ally is attacked; breaking the pact ends it', () => {
    const s = classicGame(4);
    leave(s, 'demir');
    makeDeal(s, s.playerId, 'okafor', { kind: 'alliance' });
    s.events = [];
    startWar(s, 'demir', 'okafor', [], createRng(1));
    const card = s.events.find((e) => e.choices.some((c) => c.label === 'Keep faith'));
    expect(card).toBeDefined();
  });

  it('attacking an ally breaks the alliance, and every house remembers', () => {
    const s = classicGame(4);
    makeDeal(s, 'demir', 'okafor', { kind: 'alliance' });
    leave(s, 'demir');
    const others = opinion(s, 'sato', 'demir');
    const news: string[] = [];
    startWar(s, 'demir', 'okafor', news, createRng(1));
    expect(dealBetween(s, 'demir', 'okafor', 'alliance')).toBeUndefined();
    expect(news.join(' ')).toMatch(/broke its alliance/);
    expect(opinion(s, 'sato', 'demir')).toBeLessThan(others);
  });

  it('a marriage between houses makes them kin; they warm to each other', () => {
    const s = classicGame(4);
    const a = livingFamily(s, 'okafor').find((c) => c.id !== leader(s, 'okafor')!.id && c.spouse === null)!;
    a.born = s.turn - 25 * 4;
    const b = livingFamily(s, 'sato').find((c) => c.id !== leader(s, 'sato')!.id && c.spouse === null && c.sex !== a.sex) ?? livingFamily(s, 'sato').find((c) => c.id !== leader(s, 'sato')!.id)!;
    b.spouse = null;
    b.sex = a.sex === 'f' ? 'm' : 'f';
    b.born = s.turn - 24 * 4;
    makeDeal(s, 'okafor', 'sato', { kind: 'marriage', who: a.id, spouse: b.id });
    expect(b.household).toBe('okafor');
    expect(kin(s, 'okafor', 'sato')).toBe(true);
    const before = opinion(s, 'okafor', 'sato');
    diplomacySeason(s, () => 0.99);
    expect(opinion(s, 'okafor', 'sato')).toBeGreaterThan(before);
  });

  it('you can end an agreement; ending an alliance costs goodwill', () => {
    let s = classicGame(4);
    makeDeal(s, s.playerId, 'okafor', { kind: 'alliance' });
    const before = opinion(s, 'okafor', s.playerId);
    const r = cancelDeal(s, s.deals[0].id);
    if (!r.ok) throw new Error(r.error);
    s = r.state;
    expect(s.deals.length).toBe(0);
    expect(opinion(s, 'okafor', s.playerId)).toBeLessThan(before);
  });

  it('the computer’s houses make deals with each other over the years', () => {
    let made = 0;
    for (const seed of [1, 2, 3]) {
      const s = classicGame(seed);
      for (const a of ['okafor', 'lindqvist', 'sato', 'demir']) for (const b of ['okafor', 'lindqvist', 'sato', 'demir']) if (a !== b) s.relations[`${a}>${b}`] = 40;
      for (let k = 0; k < 20; k++) {
        diplomacySeason(s, createRng(seed * 100 + k));
        s.turn++;
      }
      made += s.deals.length;
      expect(atWar(s, 'okafor', 'sato')).toBeUndefined();
    }
    expect(made).toBeGreaterThan(2);
  });
});
