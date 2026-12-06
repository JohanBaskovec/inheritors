import { describe, expect, it } from 'vitest';
import { distance, hexAt, hexCenter, neighbors, toCoord, toIndex } from '../src/sim/hex';

describe('hex grid', () => {
  it('gives six neighbours inside the map, fewer on edges', () => {
    expect(neighbors(toIndex({ col: 5, row: 5 }, 20), 20, 14)).toHaveLength(6);
    expect(neighbors(0, 20, 14)).toHaveLength(2);
  });

  it('neighbours are at distance 1', () => {
    for (const start of [toIndex({ col: 5, row: 4 }, 20), toIndex({ col: 5, row: 5 }, 20)]) {
      for (const n of neighbors(start, 20, 14)) {
        expect(distance(toCoord(start, 20), toCoord(n, 20))).toBe(1);
      }
    }
  });

  it('round-trips hex centers through hexAt', () => {
    for (let row = 0; row < 14; row++) {
      for (let col = 0; col < 20; col++) {
        const { x, y } = hexCenter({ col, row }, 30);
        expect(hexAt(x + 3, y - 4, 30)).toEqual({ col, row });
      }
    }
  });
});
