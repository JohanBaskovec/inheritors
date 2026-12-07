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

  it('members answer a call to arms when an outsider attacks one of them', () => {
    let joined = 0;
    for (let seed = 1; seed <= 8; seed++) {
      const s = classicGame(4);
      leave(s, 'demir');
      for (const id of ['okafor', 'lindqvist', 'sato']) warlike(s, id);
      const w = startWar(s, 'demir', 'okafor', [], createRng(seed));
      joined += w.defenders.length - 1;
      expect(w.attackers).toEqual(['demir']);
      // You are asked on a card.
      expect(s.events.some((e) => e.defId === 'call')).toBe(true);
    }
    expect(joined).toBeGreaterThan(4);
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

  it('a house that left comes back once it has been at peace a while, if the members will have it', () => {
    const s = classicGame(4);
    const head = leader(s, 'lindqvist')!;
    head.traits = ['kind', 'content'];
    head.skills.war = 0;
    head.belief = 'stewards';
    leave(s, 'lindqvist');
    for (const m of members(s)) s.relations[`${m}>lindqvist`] = 30;
    warSeason(s, createRng(1));
    expect(isMember(s, 'lindqvist')).toBe(false);
    s.turn += POLITICS.federation.rejoinAfter;
    const news = warSeason(s, createRng(2));
    expect(isMember(s, 'lindqvist')).toBe(true);
    expect(news.join(' ')).toMatch(/welcomed back/);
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
