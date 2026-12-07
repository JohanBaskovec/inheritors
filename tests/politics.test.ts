import { holdings as holdingsOf } from '../src/sim/factions';
import { rival } from '../src/sim/rivals';
import { player } from '../src/sim/factions';
import { describe, expect, test } from 'vitest';
import { houseDefs } from '../src/sim/houses';
import { POLITICS } from '../src/data/politics';
import { build, canBuild, canUpgrade, setOrder } from '../src/sim/actions';
import { councilSession, propose, tally } from '../src/sim/council';
import { choiceBlocked, handleDeath, resolveEvent } from '../src/sim/events';
import { findHeir, houseEffects } from '../src/sim/family';
import { distance, toCoord } from '../src/sim/hex';
import { recipeAt } from '../src/sim/recipe';
import { createRng } from '../src/sim/rng';
import { playerSeats, rivalHead, rivalSeason, rivalSeats } from '../src/sim/rivals';
import type { GameState } from '../src/sim/state';
import { endTurn } from '../src/sim/turn';
import { apply, at, blankState, classicGame } from './helpers';

describe('rival houses', () => {
  test('each house holds a hall and lands away from the landing site', () => {
    for (let seed = 1; seed <= 20; seed++) {
      const s = classicGame(seed);
      const land = toCoord(player(s).capital, s.width);
      for (const h of houseDefs(s)) {
        const held = holdingsOf(s, h.id);
        expect(held[0].kind).toBe('hall');
        expect(held[0].index).toBe(rival(s, h.id)!.capital);
        expect(distance(land, toCoord(held[0].index, s.width))).toBeGreaterThanOrEqual(3);
        for (const x of held) expect(s.tiles[x.index].owner).toBe(h.id);
        expect(rivalHead(s, h.id)!.died).toBeNull();
        expect(rivalSeats(s, h.id)).toBeGreaterThanOrEqual(1);
      }
    }
  });

  test("you can't build on a rival's hex", () => {
    const s = classicGame(4);
    const hall = holdingsOf(s, 'okafor')[0].index;
    expect(canBuild(s, hall, 'generator')).toMatch(/Okafor/);
  });

  test('a rival head dies and the heir takes over, with a shorter memory', () => {
    const s = classicGame(4);
    const r = rival(s, 'sato')!;
    const old = r.headId;
    const heir = findHeir(s, old!)!;
    rivalHead(s, 'sato')!.born = -400; // 100 years old
    s.houses.sato.opinion = 40;
    for (let k = 0; k < 40 && r.headId === old; k++) rivalSeason(s, createRng(k));
    expect(r.headId).toBe(heir.id);
    expect(s.houses.sato.opinion).toBeLessThanOrEqual(30);
    expect(heir.household).toBe('sato');
  });

  test('influence grows each season, up to the cap', () => {
    const s = classicGame(4);
    const before = player(s).influence;
    rivalSeason(s, createRng(1));
    expect(player(s).influence).toBeGreaterThan(before);
    player(s).influence = POLITICS.maxInfluence;
    rivalSeason(s, createRng(2));
    expect(player(s).influence).toBe(POLITICS.maxInfluence);
  });

  test('seats grow with wealth', () => {
    const s = classicGame(4);
    const few = playerSeats(s);
    player(s).credits = 6000;
    expect(playerSeats(s)).toBeGreaterThan(few);
  });
});

describe('the council', () => {
  test('meets every spring from year 2 with a motion', () => {
    const s = classicGame(4);
    s.turn = 3;
    councilSession(s, createRng(1), []);
    expect(s.events.length).toBe(0);
    s.turn = 4;
    // A house needs influence to spend on a motion.
    for (const id of ['okafor', 'lindqvist', 'sato', 'demir']) s.factions[id].influence = 3;
    councilSession(s, createRng(1), []);
    expect(s.events.length).toBe(0);
    for (const id of ['okafor', 'lindqvist', 'sato', 'demir']) s.factions[id].influence = 20;
    councilSession(s, createRng(1), []);
    expect(s.events[0].defId).toBe('council');
    expect(s.events[0].council!.votes.length).toBe(4);
    const proposer = s.events[0].council!.proposer;
    expect(s.factions[proposer].influence).toBe(20 - POLITICS.proposeCost);
  });

  test('your seats decide a close vote', () => {
    const m = {
      lawId: 'tax',
      option: 'levy',
      proposer: 'demir',
      playerSeats: 3,
      votes: [
        { houseId: 'demir', seats: 3, vote: 'for' as const, wavering: false },
        { houseId: 'okafor', seats: 2, vote: 'against' as const, wavering: false },
        { houseId: 'sato', seats: 2, vote: 'abstain' as const, wavering: true },
      ],
    };
    expect(tally(m, 'abstain', false).passes).toBe(true);
    expect(tally(m, 'against', false).passes).toBe(false);
    // Lobbying brings the wavering house to your side.
    expect(tally(m, 'for', true).forSeats).toBe(8);
  });

  test('a passed motion changes the law', () => {
    let s = classicGame(4);
    s.proposal = { lawId: 'robotics', option: 'banned' };
    s.turn = 4;
    player(s).credits = 30000; // enough seats to carry it
    councilSession(s, createRng(3), []);
    const card = s.events[0];
    expect(card.council!.proposer).toBe('player');
    const r = resolveEvent(s, card.id, 0);
    expect(r.ok).toBe(true);
    if (r.ok) s = r.state;
    expect(s.laws.robotics).toBe('banned');
  });

  test('proposing costs influence and only one motion at a time', () => {
    const s = classicGame(4);
    player(s).influence = 20;
    const r = propose(s, 'tax', 'tithe');
    expect(r.ok).toBe(true);
    if (!r.ok) return;
    expect(player(r.state).influence).toBe(20 - POLITICS.proposeCost);
    expect(propose(r.state, 'ai', 'banned').ok).toBe(false);
  });
});

describe('laws', () => {
  const selling = (tax: string) => {
    const s = apply(blankState(), (s) => build(s, at(2, 2), 'depot'), (s) => setOrder(s, 'ore', { sell: { limit: 1, perSeason: 0, stock: 0 } }));
    s.tiles[at(2, 2)].stock = { ore: 10 };
    player(s).population = 1;
    s.laws.tax = tax;
    const next = endTurn(s);
    return player(next).lastReport!.trades.find((t) => t.resource === 'ore')!.price;
  };

  test('a trade tax takes a share of market sales', () => {
    expect(selling('levy')).toBeLessThan(selling('none'));
  });

  test('a robotics ban stops automation', () => {
    const s = apply(blankState({ rock: [at(3, 3)] }), (s) => build(s, at(3, 3), 'mine'));
    const mine = at(3, 3);
    s.tiles[mine].tier = 'mechanized';
    s.laws.robotics = 'banned';
    expect(canUpgrade(s, mine)).toMatch(/banned/);
    s.tiles[mine].tier = 'automated';
    expect(recipeAt(s, mine).crew).toBeGreaterThan(0);
  });

  test('an AI ban silences uploaded minds and forbids new uploads', () => {
    const s: GameState = classicGame(4);
    const ilan = s.characters.find((c) => c.name === 'Ilan')!;
    ilan.died = 0;
    ilan.fate = 'uploaded';
    const withAdvisor = houseEffects(s).skills.science;
    s.laws.ai = 'banned';
    expect(houseEffects(s).skills.science).toBeLessThan(withAdvisor);
    const tomas = s.characters.find((c) => c.name === 'Tomas')!;
    tomas.born = -100;
    tomas.died = 0;
    handleDeath(s, tomas);
    const e = s.events.find((x) => x.defId === 'fate')!;
    expect(choiceBlocked(s, e.id, 1)).toMatch(/banned/);
  });
});

test('a year of seasons with rivals stays deterministic', () => {
  let a = classicGame(9);
  let b = classicGame(9);
  for (let k = 0; k < 10; k++) {
    a = endTurn(a);
    b = endTurn(b);
  }
  expect(a).toEqual(b);
});
