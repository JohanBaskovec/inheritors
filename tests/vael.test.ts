import { describe, expect, it } from 'vitest';
import { CLANS, VAEL_WAY_BY_ID } from '../src/data/clans';
import { clanAggression, clanSeason, livingClans, wayOf } from '../src/sim/clans';
import { charById, livingFamily } from '../src/sim/family';
import { createRng } from '../src/sim/rng';
import type { Clan, GameState } from '../src/sim/state';
import { classicGame } from './helpers';

/** A clan made to order: its leader's way, and a rival house's building in reach of its village. */
function setup(way: string): { s: GameState; c: Clan; target: string; index: number } {
  const s = classicGame(4);
  const c = livingClans(s)[0];
  charById(s, c.headId)!.belief = way;
  const target = 'okafor';
  // An okafor building next to the village, with stores.
  const index = s.tiles.findIndex((t, i) => !t.building && !t.owner && i !== c.village && Math.abs((i % s.width) - (c.village % s.width)) <= 2 && Math.abs(Math.floor(i / s.width) - Math.floor(c.village / s.width)) <= 2);
  s.tiles[index].owner = target;
  s.tiles[index].building = 'generator';
  s.tiles[index].stock = { food: 40 };
  s.factions[target].army.troops = 0;
  s.factions[target].army.drones = 0;
  return { s, c, target, index };
}

describe('the Vael as active factions', () => {
  it('every clan has a leader with a family and a way of life, drawn at random', () => {
    const ways = new Set<string>();
    for (let seed = 1; seed <= 8; seed++) {
      const s = classicGame(seed);
      expect(s.clans.length).toBeGreaterThanOrEqual(1);
      expect(s.clans.length).toBeLessThanOrEqual(CLANS.count[1]);
      for (const c of s.clans) {
        const head = charById(s, c.headId)!;
        expect(head.household).toBe(c.id);
        expect(VAEL_WAY_BY_ID[head.belief!]).toBeDefined();
        expect(livingFamily(s, c.id).length).toBeGreaterThanOrEqual(3);
        expect(c.leader).toBe(head.name);
        ways.add(wayOf(s, c).id);
      }
    }
    expect(ways.size).toBeGreaterThanOrEqual(3);
  });

  it('a clan acts as its leader does: a ruthless warrior leading raiders is quick to fight', () => {
    const { s, c } = setup('traders');
    const head = charById(s, c.headId)!;
    head.traits = ['kind'];
    head.skills.war = 0;
    const calm = clanAggression(s, c);
    head.belief = 'raiders';
    head.traits = ['ruthless'];
    head.skills.war = 15;
    expect(clanAggression(s, c)).toBeGreaterThan(calm + 0.5);
  });

  it('raiders carry off the stores of a weak house in reach', () => {
    const { s, c, index } = setup('raiders');
    c.people = 20;
    let k = 0;
    while ((s.tiles[index].stock.food ?? 0) === 40 && k < 60) {
      s.turn++;
      clanSeason(s, createRng(k++));
    }
    expect(s.tiles[index].stock.food).toBeLessThan(40);
  });

  it('a strong house a clan has driven to hatred drives it out', () => {
    const { s, c, target } = setup('raiders');
    c.people = 20;
    s.factions[target].army.troops = 2;
    // Each raid that gets through angers the house.
    let k = 0;
    while ((s.relations[`${target}>${c.id}`] ?? 0) === 0 && k < 60) {
      s.turn++;
      clanSeason(s, createRng(k++));
    }
    expect(s.relations[`${target}>${c.id}`]).toBeLessThan(0);
    const head = charById(s, s.factions[target].headId)!;
    head.traits = ['ruthless', 'ambitious'];
    head.skills.war = 15;
    // Raided into hatred, with an army at home.
    s.relations[`${target}>${c.id}`] = -90;
    s.factions[target].army.troops = 40;
    const news = clanSeason(s, createRng(1));
    expect(news.join(' ')).toMatch(/drove .* from their village/);
    expect(c.gone).toBe(true);
    expect(s.tiles[c.village].terrain).toBe('plains');
  });

  it('trading clans sell biomass and medicine to friendly houses', () => {
    const { s, c, target } = setup('traders');
    c.relations[target] = 50;
    s.factions[target].credits = 5000;
    const cap = s.factions[target].capital;
    const before = s.tiles[cap].stock.biomass ?? 0;
    for (let k = 0; k < 4; k++) clanSeason(s, createRng(k));
    expect(s.tiles[cap].stock.biomass ?? 0).toBeGreaterThan(before);
    expect(s.factions[target].credits).toBeLessThan(5000);
  });

  it('when a leader dies the heir leads, and the clan follows the heir’s way', () => {
    const { s, c } = setup('traders');
    const old = charById(s, c.headId)!;
    old.born = -500;
    old.traits = [];
    const kids = livingFamily(s, c.id).filter((p) => p.parents.includes(old.id));
    for (const k of kids) k.belief = 'raiders';
    let news: string[] = [];
    let n = 0;
    while (c.headId === old.id && n < 200) {
      s.turn++;
      news = clanSeason(s, createRng(n++));
    }
    expect(c.headId).not.toBe(old.id);
    expect(c.leader).toBe(charById(s, c.headId)!.name);
    expect(news.join(' ')).toMatch(/leads the clan now/);
  });
});
