import { player } from '../src/sim/factions';
import { describe, expect, test } from 'vitest';
import { build, setPaused } from '../src/sim/actions';
import { newGame } from '../src/sim/mapgen';
import { endTurn } from '../src/sim/turn';
import { canReset, canUndo, newLog, record, resetTurn, revealsChance, undo } from '../src/sim/undo';
import { describeAction } from '../src/ui/feedback';
import type { GameState } from '../src/sim/state';

const ok = (r: { ok: boolean }) => (r as unknown as { state: GameState }).state;

function twoBuilds() {
  const s0 = newGame(5);
  const plains = s0.tiles.map((_, i) => i).filter((i) => s0.tiles[i].terrain === 'plains' && !s0.tiles[i].building && !s0.tiles[i].owner && i !== player(s0).capital);
  const s1 = ok(build(s0, plains[0], 'generator'));
  const s2 = ok(build(s1, plains[5], 'generator'));
  let log = newLog(s0);
  log = record(log, s0, s1, describeAction(s0, s1)).log;
  log = record(log, s1, s2, describeAction(s1, s2)).log;
  return { s0, s1, s2, log, plains };
}

describe('undo within a turn', () => {
  test('actions undo one at a time, newest first', () => {
    const { s0, s1, s2, log } = twoBuilds();
    expect(canUndo(log)).toBe('build generator');
    const u1 = undo(log)!;
    expect(u1.state).toBe(s1);
    expect(player(u1.state).credits).toBeGreaterThan(player(s2).credits);
    const u2 = undo(u1.log)!;
    expect(u2.state).toBe(s0);
    expect(undo(u2.log)).toBeNull();
  });

  test('reset goes back to the start, and can itself be undone', () => {
    const { s0, s2, log } = twoBuilds();
    expect(canReset(log, s2)).toBe(true);
    const r = resetTurn(log, s2)!;
    expect(r.state).toBe(s0);
    expect(canReset(r.log, r.state)).toBe(false);
    expect(canUndo(r.log)).toBe('reset turn');
    expect(undo(r.log)!.state).toBe(s2);
  });

  test('pausing is a move like any other', () => {
    const { s1, plains } = twoBuilds();
    const p = ok(setPaused(s1, plains[0], true));
    expect(revealsChance(s1, p)).toBe(false);
    expect(describeAction(s1, p)).toBe('pause generator');
  });

  test('anything that rolls dice locks in what came before', () => {
    const { s2, log } = twoBuilds();
    const rolled = { ...s2, rngState: s2.rngState + 1 };
    const rec = record(log, s2, rolled, 'scheme');
    expect(rec.locked).toBe(true);
    expect(canUndo(rec.log)).toBeNull();
    expect(rec.log.start).toBe(rolled);
  });

  test('an event card answered or drawn locks in too', () => {
    const { s2, log } = twoBuilds();
    const drawn = { ...s2, events: [...s2.events, { id: 999, defId: 'x', title: '', text: '', subjectId: null, choices: [] }] };
    expect(record(log, s2, drawn, 'x').locked).toBe(true);
  });

  test('a new season is a new log', () => {
    const { s2 } = twoBuilds();
    expect(revealsChance(s2, endTurn(s2))).toBe(true);
  });
});
