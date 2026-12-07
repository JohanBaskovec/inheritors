import type { HouseDef } from '../src/data/houses';

/** The four houses hand-made test states use, so tests can name them. Each founding head holds the belief given. */
function house(name: string, belief: string, color: string): HouseDef {
  return { id: name.toLowerCase(), name: `House ${name}`, color, belief };
}

export const TEST_HOUSES: HouseDef[] = [
  house('Okafor', 'industrialists', '#3e9d6a'),
  house('Lindqvist', 'stewards', '#5b82c9'),
  house('Sato', 'technocrats', '#c95b63'),
  house('Demir', 'militarists', '#9b6bd1'),
];
