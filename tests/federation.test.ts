import { describe, expect, it } from 'vitest';
import { POLITICS } from '../src/data/politics';
import { WAR } from '../src/data/war';
import { isMember, leave, members } from '../src/sim/federation';
import { opinion } from '../src/sim/relations';
import { createRng } from '../src/sim/rng';
import { leader } from '../src/sim/temper';
import { atWar, reasonsForWar, startWar, warSeason } from '../src/sim/war';
import { classicGame } from './helpers';
import type { GameState } from '../src/sim/state';

/** A house spoiling for a fight: a ruthless warrior at its head and a big army. */
function warlike(s: GameState, id: string) {
  const head = leader(s, id)!;
  head.traits = ['ruthless', 'ambitious'];
  head.skills.war = 20;
  s.factions[id].army.troops = 40;
}

describe('the federation and wars between houses', () => {
  it('a house that hates a fellow member leaves the federation to make war on it', () => {
    const s = classicGame(4);
    warlike(s, 'demir');
    s.relations['demir>okafor'] = -90;
    expect(reasonsForWar(s, 'demir', 'okafor')).toContain('hatred');
    const news: string[] = [];
    for (let k = 0; k < 40 && !atWar(s, 'demir', 'okafor'); k++) news.push(...warSeason(s, createRng(k)));
    const w = atWar(s, 'demir', 'okafor')!;
    expect(w.attackers[0]).toBe('demir');
    expect(w.defenders[0]).toBe('okafor');
    expect(isMember(s, 'demir')).toBe(false);
    expect(isMember(s, 'okafor')).toBe(true);
    expect(news.join(' ')).toMatch(/House Demir left the federation, to make war on House Okafor/);
    // Every member thinks less of a house that left.
    expect(opinion(s, 'sato', 'demir')).toBeLessThanOrEqual(POLITICS.federation.leaveOpinion + 15);
  });

  it('a rare find on a neighbour’s land is a reason for war', () => {
    const s = classicGame(4);
    const i = s.tiles.findIndex((t) => t.owner === 'okafor' && !t.building);
    s.tiles[i].rare = 'crystal';
    s.tiles[i].surveyed = ['demir'];
    expect(reasonsForWar(s, 'demir', 'okafor')).toContain('a rare find on their land');
    expect(reasonsForWar(s, 'sato', 'okafor')).not.toContain('a rare find on their land');
  });

  it('when an outsider attacks a member, the council votes on going to war as one; if it passes, every member joins', () => {
    let passed = 0;
    for (let seed = 1; seed <= 8; seed++) {
      const s = classicGame(4);
      s.factions[s.playerId].ai = true;
      leave(s, 'demir');
      for (const id of ['okafor', 'lindqvist', 'sato']) warlike(s, id);
      const news: string[] = [];
      const w = startWar(s, 'demir', 'okafor', news, createRng(seed));
      expect(w.attackers).toEqual(['demir']);
      expect(news.join(' ')).toMatch(/The council voted on going to war for House Okafor/);
      if (w.defenders.length > 1) {
        passed++;
        expect(w.defenders).toContain(s.playerId);
      }
    }
    expect(passed).toBeGreaterThan(4);
  });

  it('you vote on the call to arms on a card when you sit on the council', () => {
    const s = classicGame(4);
    leave(s, 'demir');
    s.events = [];
    startWar(s, 'demir', 'okafor', [], createRng(1));
    const card = s.events.find((e) => e.council?.kind === 'war');
    expect(card).toBeDefined();
    expect(card!.choices.map((c) => c.label)).toEqual(['Vote for', 'Vote against', 'Abstain']);
  });

  it('wars between the computer’s houses end: tribute when one side wins, white peace when it drags on', () => {
    const s = classicGame(4);
    leave(s, 'demir');
    const w = startWar(s, 'demir', 'okafor', [], createRng(1));
    w.defenders = ['okafor'];
    s.events = [];
    w.score = 70;
    const before = s.factions.demir.credits;
    warSeason(s, createRng(2));
    expect(atWar(s, 'demir', 'okafor')).toBeUndefined();
    expect(s.factions.demir.credits).toBeGreaterThan(before);
    const w2 = startWar(s, 'okafor', 'sato', [], createRng(3));
    w2.since = s.turn - WAR.ai.peaceAfter;
    for (const id of ['okafor', 'sato']) s.factions[id].army.troops = 0;
    warSeason(s, createRng(4));
    expect(atWar(s, 'okafor', 'sato')).toBeUndefined();
  });

  it('a house that left asks to come back once it has been at peace a while, and the council votes', () => {
    const s = classicGame(4);
    s.factions[s.playerId].ai = true;
    const head = leader(s, 'lindqvist')!;
    head.traits = ['kind', 'content'];
    head.skills.war = 0;
    head.belief = 'stewards';
    leave(s, 'lindqvist');
    for (const m of members(s)) s.relations[`${m}>lindqvist`] = 30;
    s.houses.lindqvist.opinion = 30;
    warSeason(s, createRng(1));
    expect(isMember(s, 'lindqvist')).toBe(false);
    s.turn += POLITICS.federation.rejoinAfter;
    const news = warSeason(s, createRng(2));
    expect(news.join(' ')).toMatch(/council voted on letting House Lindqvist back into the federation: passed/);
    expect(isMember(s, 'lindqvist')).toBe(true);
  });

  it('turned away by the council, a house waits another spell before asking again', () => {
    const s = classicGame(4);
    s.factions[s.playerId].ai = true;
    const head = leader(s, 'lindqvist')!;
    head.traits = ['kind', 'content'];
    head.skills.war = 0;
    head.belief = 'stewards';
    leave(s, 'lindqvist');
    for (const m of members(s)) s.relations[`${m}>lindqvist`] = -50;
    s.turn += POLITICS.federation.rejoinAfter;
    const news = warSeason(s, createRng(2));
    expect(news.join(' ')).toMatch(/failed/);
    expect(isMember(s, 'lindqvist')).toBe(false);
    expect(s.factions.lindqvist.leftTurn).toBe(s.turn);
  });

  it('outside the federation a house has no council seat and pays no trade tax', async () => {
    const { rivalSeats } = await import('../src/sim/rivals');
    const { sellPrice } = await import('../src/sim/market');
    const s = classicGame(4);
    s.laws.tax = 'levy';
    const taxed = sellPrice(s, 'sato', 100);
    expect(rivalSeats(s, 'sato')).toBeGreaterThan(0);
    leave(s, 'sato');
    expect(rivalSeats(s, 'sato')).toBe(0);
    expect(sellPrice(s, 'sato', 100)).toBeGreaterThan(taxed);
  });
});

describe('the council rebuilt', () => {
  it('seats come from wealth, land and influence, the same for every member', async () => {
    const { seats } = await import('../src/sim/rivals');
    const s = classicGame(4);
    s.factions.sato.credits = 0;
    s.factions.sato.influence = 0;
    const base = seats(s, 'sato');
    s.factions.sato.influence = POLITICS.influencePerSeat;
    expect(seats(s, 'sato')).toBe(base + 1);
    let n = 0;
    for (const t of s.tiles) if (!t.owner && n < POLITICS.landPerSeat) {
      t.owner = 'sato';
      n++;
    }
    expect(seats(s, 'sato')).toBe(base + 2);
    s.factions.sato.credits = POLITICS.creditsPerSeat;
    expect(seats(s, 'sato')).toBe(base + 3);
  });

  it('the computer’s houses earn influence each season', async () => {
    const { rivalSeason } = await import('../src/sim/rivals');
    const s = classicGame(4);
    const before = s.factions.okafor.influence;
    rivalSeason(s, createRng(1));
    expect(s.factions.okafor.influence).toBeGreaterThan(before);
  });
});
