import { describe, expect, it } from 'vitest';
import { WEAVE, WEAVE_AI as A } from '../src/data/weave';
import { holdings, player } from '../src/sim/factions';
import { livingFamily } from '../src/sim/family';
import { distance, neighbors, toCoord } from '../src/sim/hex';
import { exposureGain } from '../src/sim/spores';
import { createRng } from '../src/sim/rng';
import type { GameState } from '../src/sim/state';
import { leader } from '../src/sim/temper';
import { canClear, clearForest } from '../src/sim/weave';
import { organs, weaveAISeason, weavePact, weaveRegard } from '../src/sim/weaveAI';
import { classicGame } from './helpers';

/** A forest hex next to a plains hex that is free to build on, away from every seat. */
function edgeSpot(s: GameState): { forest: number; plains: number; more: number } {
  const seats = new Set(Object.values(s.factions).map((f) => f.capital));
  for (let i = 0; i < s.tiles.length; i++) {
    if (s.tiles[i].terrain !== 'forest' || s.tiles[i].building) continue;
    const around = neighbors(i, s.width, s.height);
    const plains = around.find((n) => s.tiles[n].terrain === 'plains' && !s.tiles[n].owner && !s.tiles[n].building && !seats.has(n));
    const more = around.find((n) => n !== plains && s.tiles[n].terrain === 'forest' && !s.tiles[n].building);
    if (plains !== undefined && more !== undefined) return { forest: i, plains, more };
  }
  throw new Error('no spot');
}

describe('the Weave as a player in the house campaign', () => {
  it('takes its turn each spring: income, then organs', () => {
    const s = classicGame(4);
    s.turn = 3;
    weaveAISeason(s, createRng(1));
    expect(s.weave.biomass).toBe(0);
    s.turn = 4;
    weaveAISeason(s, createRng(1));
    expect(s.weave.spores).toBeGreaterThan(0);
    for (let year = 2; year <= 6; year++) {
      s.turn = year * 4;
      weaveAISeason(s, createRng(year));
    }
    expect(organs(s).length).toBeGreaterThan(0);
    for (const i of organs(s)) expect(s.tiles[i].terrain).toBe('forest');
  });

  it('storms the house it hates most', () => {
    const s = classicGame(4);
    s.weave.regard.okafor = -60;
    s.weave.spores = A.stormCost;
    s.factions.okafor.credits = 1000;
    s.factions.okafor.army.troops = 20;
    s.turn = 4;
    weaveAISeason(s, createRng(1));
    expect(s.factions.okafor.credits).toBeLessThan(1000);
    expect(s.factions.okafor.army.troops).toBeLessThan(20);
  });

  it('overgrows a work of yours at the forest edge when it hates you, but never your seat', () => {
    const s = classicGame(4);
    const { forest, plains, more } = edgeSpot(s);
    s.tiles[plains].owner = s.playerId;
    s.tiles[plains].building = 'smelter';
    s.tiles[forest].building = 'den';
    s.tiles[more].building = 'den';
    player(s).army.troops = 0;
    s.weave.attitude = -90;
    s.weave.biomass = 500;
    s.turn = 4;
    const news = weaveAISeason(s, createRng(2));
    expect(news.join(' ')).toMatch(/overgrew your smelter/);
    expect(s.tiles[plains].building).toBeNull();
    expect(s.tiles[plains].terrain).toBe('forest');
    expect(s.tiles[player(s).capital].building).not.toBeNull();
  });

  it('spares what keeps a house alive', () => {
    const s = classicGame(4);
    const { forest, plains } = edgeSpot(s);
    s.tiles[plains].owner = s.playerId;
    s.tiles[plains].building = 'hydroponics';
    s.tiles[forest].building = 'den';
    s.weave.attitude = -90;
    s.weave.biomass = 500;
    s.turn = 4;
    weaveAISeason(s, createRng(2));
    expect(s.tiles[plains].building).toBe('hydroponics');
  });

  it('a house it loves, whose colonists are Touched, swears a pact and is fed by it', () => {
    const s = classicGame(4);
    s.weave.regard.sato = 80;
    s.weave.touched.sato = 40;
    s.weave.spores = 30;
    s.turn = 4;
    weaveAISeason(s, createRng(1));
    expect(weavePact(s, 'sato')).toBe(true);
    const credits = s.factions.sato.credits;
    s.turn = 8;
    weaveAISeason(s, createRng(2));
    expect(s.factions.sato.credits).toBeGreaterThanOrEqual(credits + A.pactGift - 1);
  });

  it('a warlike house it hates burns the forest at its edge; the Weave hates it more', () => {
    const s = classicGame(4);
    leader(s, 'demir')!.belief = 'militarists';
    s.factions.demir.credits = 5000;
    s.weave.regard.demir = -60;
    // Forest at the edge of Demir's land.
    const land = s.tiles.findIndex((t, i) => t.owner === 'demir' && i !== s.factions.demir.capital);
    const edge = neighbors(land, s.width, s.height).find((n) => !s.tiles[n].owner && !s.tiles[n].building)!;
    s.tiles[edge].terrain = 'forest';
    const forest = () => s.tiles.filter((t) => t.terrain === 'forest').length;
    const before = forest();
    s.turn = 1;
    weaveAISeason(s, () => 0);
    expect(forest()).toBeLessThan(before);
    expect(weaveRegard(s, 'demir')).toBeLessThan(-60);
  });

  it('calls you to communion when it is warm and you have a voice that hears it', () => {
    const s = classicGame(4);
    livingFamily(s)[0].traits.push('touched');
    s.weave.attitude = 40;
    s.turn = 4;
    weaveAISeason(s, createRng(1));
    const card = s.events.find((e) => e.defId === 'commune');
    expect(card?.text).toMatch(/reaches for your house/);
  });

  it('you can cut down one of its organs; it feels it twice over', () => {
    const s = classicGame(4);
    const { forest } = edgeSpot(s);
    s.tiles[forest].building = 'spore_tower';
    player(s).credits = 1000;
    expect(canClear(s, forest, false)).toBeNull();
    const r = clearForest(s, forest, false);
    if (!r.ok) throw new Error(r.error);
    expect(r.state.tiles[forest].building).toBeNull();
    expect(r.state.weave.attitude).toBe(-2 * WEAVE.clearHarm);
  });

  it('its spore towers reach your colonists', () => {
    const s = classicGame(4);
    const before = exposureGain(s);
    const seat = toCoord(holdings(s, s.playerId)[0].index, s.width);
    const spot = s.tiles.findIndex((t, i) => !t.building && !t.road && distance(seat, toCoord(i, s.width)) === 2);
    s.tiles[spot].owner = null;
    s.tiles[spot].terrain = 'forest';
    s.tiles[spot].building = 'spore_tower';
    expect(exposureGain(s)).toBe(before + A.towerExposure);
  });
});
