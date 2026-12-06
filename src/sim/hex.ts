// Pointy-top hexes in "odd-r" offset coordinates: odd rows are shifted right.

export interface Coord {
  col: number;
  row: number;
}

const ODD_R_NEIGHBORS: [number, number][][] = [
  [[1, 0], [0, -1], [-1, -1], [-1, 0], [-1, 1], [0, 1]],
  [[1, 0], [1, -1], [0, -1], [-1, 0], [0, 1], [1, 1]],
];

export function toIndex(c: Coord, width: number): number {
  return c.row * width + c.col;
}

export function toCoord(index: number, width: number): Coord {
  return { col: index % width, row: Math.floor(index / width) };
}

export function inBounds(c: Coord, width: number, height: number): boolean {
  return c.col >= 0 && c.row >= 0 && c.col < width && c.row < height;
}

export function neighbors(index: number, width: number, height: number): number[] {
  const { col, row } = toCoord(index, width);
  const out: number[] = [];
  for (const [dc, dr] of ODD_R_NEIGHBORS[row & 1]) {
    const n = { col: col + dc, row: row + dr };
    if (inBounds(n, width, height)) out.push(toIndex(n, width));
  }
  return out;
}

function toCube(c: Coord): [number, number, number] {
  const x = c.col - (c.row - (c.row & 1)) / 2;
  const z = c.row;
  return [x, -x - z, z];
}

export function distance(a: Coord, b: Coord): number {
  const [ax, ay, az] = toCube(a);
  const [bx, by, bz] = toCube(b);
  return Math.max(Math.abs(ax - bx), Math.abs(ay - by), Math.abs(az - bz));
}

/** Center of a hex in world units, for a hex of the given radius. */
export function hexCenter(c: Coord, radius: number): { x: number; y: number } {
  return {
    x: radius * Math.sqrt(3) * (c.col + 0.5 * (c.row & 1)),
    y: radius * 1.5 * c.row,
  };
}

/** The hex containing a world point. */
export function hexAt(x: number, y: number, radius: number): Coord {
  // Fractional axial coordinates, then cube rounding.
  const q = ((Math.sqrt(3) / 3) * x - (1 / 3) * y) / radius;
  const r = ((2 / 3) * y) / radius;
  let cx = Math.round(q);
  let cz = Math.round(r);
  let cy = Math.round(-q - r);
  const dx = Math.abs(cx - q);
  const dy = Math.abs(cy - (-q - r));
  const dz = Math.abs(cz - r);
  if (dx > dy && dx > dz) cx = -cy - cz;
  else if (dy <= dz) cz = -cx - cy;
  return { col: cx + (cz - (cz & 1)) / 2 + 0, row: cz + 0 };
}
