import { describe, expect, test } from 'vitest';
import { SPORES } from '../src/data/weave';
import { build } from '../src/sim/actions';
import { resolveEvent } from '../src/sim/events';
import { livingFamily } from '../src/sim/family';
import { newGame } from '../src/sim/mapgen';
import { createRng } from '../src/sim/rng';
import { migrate } from '../src/save/migrate';
import { canCommune, commune, exposureGain, hearsWeave, maskCost, setMasks, sporeSeason } from '../src/sim/spores';
import type { GameState } from '../src/sim/state';
import { clearForest } from '../src/sim/weave';
import { apply, at } from './helpers';

/** A real game with a harvester working in its forest. */
function harvesting(): GameState {
  const s = newGame(5);
  s.credits = 2000;
  const i = s.tiles.findIndex((t) => t.terrain === 'forest');
  return apply(s, (x) => build(x, i, 'harvester'));
}

function touchHead(s: GameState) {
  const head = s.characters.find((c) => c.id === s.headId)!;
  head.traits.push('touched');
  return head;
}

describe('spores', () => {
  test('harvester crews breathe them in; masks cut the gain', () => {
    const s = harvesting();
    expect(exposureGain(s)).toBe(SPORES.perHarvesterCrew);
    for (let k = 0; k < 10; k++) sporeSeason(s, createRng(k));
    const bare = s.spores.colony;
    expect(bare).toBeGreaterThan(0);
    const masked = apply(harvesting(), (x) => setMasks(x, 'colony', true));
    expect(maskCost(masked)).toBe(Math.ceil(masked.population * SPORES.maskCostPerColonist));
    const before = masked.credits;
    for (let k = 0; k < 10; k++) sporeSeason(masked, createRng(k));
    expect(masked.spores.colony).toBeLessThan(bare);
    expect(masked.credits).toBe(before - 10 * maskCost(masked));
  });

  test('masks come off when there is no money for them', () => {
    const s = apply(harvesting(), (x) => setMasks(x, 'colony', true));
    s.credits = 0;
    const news = sporeSeason(s, createRng(1));
    expect(s.spores.masks).toBe(false);
    expect(news.join(' ')).toMatch(/masks/);
  });

  test('a family member who breathes enough becomes Touched', () => {
    const s = harvesting();
    const head = s.characters.find((c) => c.id === s.headId)!;
    head.exposure = SPORES.personTouchedAt - 0.5;
    expect(hearsWeave(s)).toBe(false);
    sporeSeason(s, createRng(1));
    expect(head.traits).toContain('touched');
    expect(hearsWeave(s)).toBe(true);
    const masked = apply(harvesting(), (x) => setMasks(x, 'family', true));
    livingFamily(masked).forEach((c) => (c.exposure = SPORES.personTouchedAt - 0.5));
    sporeSeason(masked, createRng(1));
    expect(livingFamily(masked).some((c) => c.traits.includes('touched'))).toBe(false);
  });

  test('a heavily exposed colony grows Touched colonists, up to a share', () => {
    const s = harvesting();
    s.spores.colony = 100;
    for (let k = 0; k < 200; k++) sporeSeason(s, () => 0);
    expect(s.spores.touched).toBe(Math.floor(s.population * SPORES.touchedShareMax));
  });
});

describe('communion', () => {
  test('needs a Touched member of the family, once a year', () => {
    const s = harvesting();
    expect(canCommune(s)).toMatch(/Touched/);
    touchHead(s);
    expect(canCommune(s)).toBeNull();
    const r = commune(s);
    if (!r.ok) throw new Error(r.error);
    expect(r.state.events[0].defId).toBe('commune');
    expect(canCommune(r.state)).toMatch(/under way|once a year/);
    const later = structuredClone(r.state);
    later.events = [];
    expect(canCommune(later)).toMatch(/once a year/);
    later.turn += SPORES.communeEvery;
    expect(canCommune(later)).toBeNull();
  });

  test('the pact warms the Weave, and clearing forest breaks it', () => {
    const s = harvesting();
    touchHead(s);
    let next = apply(s, commune);
    const card = next.events[0];
    const pact = card.choices.findIndex((c) => c.label.includes('pact'));
    const r = resolveEvent(next, card.id, pact);
    if (!r.ok) throw new Error(r.error);
    next = r.state;
    expect(next.weave.attitude).toBe(s.weave.attitude + SPORES.pactGain);
    expect(next.weave.pactUntil).toBe(next.turn + SPORES.pactSeasons);
    const forest = next.tiles.findIndex((t) => t.terrain === 'forest' && !t.building);
    const before = next.weave.attitude;
    const cleared = apply(next, (x) => clearForest(x, forest, false));
    expect(cleared.weave.pactUntil).toBe(0);
    expect(cleared.weave.attitude).toBeLessThan(before - SPORES.pactBreak);
  });

  test('gifts need trust; offerings need biomass', () => {
    const s = harvesting();
    touchHead(s);
    const card = apply(s, commune).events[0];
    expect(card.choices.find((c) => c.label.includes('gifts'))!.locked).toBeTruthy();
    expect(card.choices.find((c) => c.label.includes('biomass'))!.locked).toBeTruthy();
    s.weave.attitude = 30;
    s.tiles[at(0, 0)].stock.biomass = 20;
    const warm = apply(s, commune).events[0];
    expect(warm.choices.find((c) => c.label.includes('gifts'))!.locked).toBeFalsy();
    expect(warm.choices.find((c) => c.label.includes('biomass'))!.locked).toBeFalsy();
  });
});

test('a phase 4 weave save gains spores', () => {
  const v8 = structuredClone(newGame(6)) as Partial<GameState> & { version: number };
  v8.version = 8;
  delete v8.spores;
  const w = v8.weave as Partial<GameState['weave']>;
  delete w.pactUntil;
  delete w.communedTurn;
  const m = migrate(v8)!;
  expect(m.version).toBe(11);
  expect(m.spores).toEqual({ colony: 0, touched: 0, masks: false, familyMasks: false });
  expect(m.weave.pactUntil).toBe(0);
  expect(canCommune(m)).toMatch(/Touched/);
});
