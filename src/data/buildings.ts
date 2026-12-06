import type { ResourceId } from './resources';
import type { TerrainId } from './terrain';

export type BuildingId = 'generator' | 'mine' | 'smelter' | 'depot';

export type Amounts = Partial<Record<ResourceId, number>>;

export interface BuildingDef {
  id: BuildingId;
  name: string;
  cost: number;
  terrain: TerrainId[];
  /** Consumed per season to run. */
  inputs: Amounts;
  /** Produced per season when running. */
  outputs: Amounts;
  /** Sells up to `max` units of a good per season at its price. */
  sells?: { resource: ResourceId; max: number };
  description: string;
}

/**
 * The order of this list is the order buildings run each season, so goods
 * made earlier in the chain can be used later in the same season.
 */
export const BUILDING_LIST: BuildingDef[] = [
  {
    id: 'generator',
    name: 'Generator',
    cost: 80,
    terrain: ['plains'],
    inputs: {},
    outputs: { power: 6 },
    description: 'Burns reactor fuel from the landing ships.',
  },
  {
    id: 'mine',
    name: 'Mine',
    cost: 50,
    terrain: ['rock'],
    inputs: { power: 2 },
    outputs: { ore: 4 },
    description: 'Digs ore out of rock deposits.',
  },
  {
    id: 'smelter',
    name: 'Smelter',
    cost: 120,
    terrain: ['plains'],
    inputs: { power: 3, ore: 4 },
    outputs: { alloy: 2 },
    description: 'Turns ore into alloy.',
  },
  {
    id: 'depot',
    name: 'Trade depot',
    cost: 60,
    terrain: ['plains'],
    inputs: {},
    outputs: {},
    sells: { resource: 'alloy', max: 6 },
    description: 'Sells alloy to the colony market.',
  },
];

export const BUILDINGS = Object.fromEntries(BUILDING_LIST.map((b) => [b.id, b])) as Record<
  BuildingId,
  BuildingDef
>;
