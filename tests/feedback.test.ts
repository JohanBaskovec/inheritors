import { player } from '../src/sim/factions';
import { describe, expect, test } from 'vitest';
import { sees } from '../src/sim/fog';
import { newGame } from '../src/sim/mapgen';
import { diffCues } from '../src/ui/feedback';

const game = () => newGame(7);

describe('action feedback', () => {
  test('nothing changed, nothing felt', () => {
    const s = game();
    const cues = diffCues(s, s, null);
    expect(cues.sounds).toEqual([]);
    expect(cues.bursts).toEqual([]);
    expect(cues.heavy).toBe(false);
  });

  test('a building rises with a thud and shows what it cost', () => {
    const prev = game();
    const next = structuredClone(prev);
    const i = next.tiles.findIndex((t, k) => t.terrain === 'rock' && !t.building && sees(prev, k, prev.playerId));
    next.tiles[i].building = 'mine';
    player(next).credits -= 60;
    const cues = diffCues(prev, next, i);
    expect(cues.sounds[0]).toBe('build');
    expect(cues.bursts).toEqual([{ index: i, kind: 'build' }]);
    expect(cues.floats[0]).toMatchObject({ index: i, text: '−60¢' });
    expect(cues.light).toBe(true);
  });

  test('burning the forest is heavy; cutting it is not', () => {
    const prev = game();
    const i = prev.tiles.findIndex((t, k) => t.terrain === 'forest' && sees(prev, k, prev.playerId));
    expect(i).toBeGreaterThanOrEqual(0);
    const cut = structuredClone(prev);
    cut.tiles[i].terrain = 'plains';
    expect(diffCues(prev, cut, i)).toMatchObject({ sounds: ['chop'], heavy: false });
    const burned = structuredClone(cut);
    player(burned).pollution += 5;
    const cues = diffCues(prev, burned, i);
    expect(cues.sounds).toContain('burn');
    expect(cues.bursts[0].kind).toBe('burn');
    expect(cues.heavy).toBe(true);
  });

  test('what happens out of sight goes unseen', () => {
    const prev = game();
    const next = structuredClone(prev);
    const i = next.tiles.findIndex((t, k) => t.terrain === 'rock' && !sees(prev, k, prev.playerId));
    next.tiles[i].building = 'mine';
    expect(diffCues(prev, next, null).bursts).toEqual([]);
  });

  test('a death tolls and shakes', () => {
    const prev = game();
    const next = structuredClone(prev);
    next.characters[0].died = next.turn;
    const cues = diffCues(prev, next, null);
    expect(cues.sounds).toContain('death');
    expect(cues.heavy).toBe(true);
  });

  test('at most two sounds an action', () => {
    const prev = game();
    const next = structuredClone(prev);
    next.characters[0].died = next.turn;
    next.laws = { ...next.laws, zz: 'x' };
    player(next).army.troops += 5;
    const i = next.tiles.findIndex((t, k) => t.terrain === 'rock' && !t.building && sees(prev, k, prev.playerId));
    next.tiles[i].building = 'mine';
    expect(diffCues(prev, next, null).sounds.length).toBe(2);
  });
});
