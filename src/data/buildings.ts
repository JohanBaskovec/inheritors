import type { ResourceId } from './resources';
import type { TerrainId } from './terrain';

export type BuildingId =
  | 'generator'
  | 'purifier'
  | 'hydroponics'
  | 'mine'
  | 'smelter'
  | 'fabricator'
  | 'habitat'
  | 'depot'
  | 'outpost'
  | 'extractor'
  | 'hall'
  | 'harvester'
  | 'biolab'
  | 'heart'
  | 'spore_tower'
  | 'digester'
  | 'den';

export type Amounts = Partial<Record<ResourceId, number>>;

export interface BuildingDef {
  id: BuildingId;
  name: string;
  cost: number;
  terrain: TerrainId[];
  /** Colonists needed to run it at the manual tier. */
  crew: number;
  /** Consumed per season to run. */
  inputs: Amounts;
  /** Produced per season when running. */
  outputs: Amounts;
  /** Colonists it houses. */
  housing?: number;
  /** Goods a trade depot can buy or sell per season, in total. */
  tradeCapacity?: number;
  /** Extra output per neighbouring building of a kind, up to a maximum. */
  bonus?: { neighbor: BuildingId; perNeighbor: Amounts; max: number };
  /** Must stand on a rare deposit, whose goods it makes. */
  deposit?: boolean;
  /** Whether automation tiers apply. */
  upgradable: boolean;
  description: string;
}

/**
 * The order of this list is the order buildings get crews and run each
 * season: power and food first, then each chain from raw goods to finished
 * ones, so goods made earlier can be used later in the same season.
 */
export const BUILDING_LIST: BuildingDef[] = [
  {
    id: 'generator',
    name: 'Generator',
    cost: 80,
    terrain: ['plains', 'highlands', 'dust', 'tundra', 'volcanic'],
    crew: 1,
    inputs: {},
    outputs: { power: 6 },
    upgradable: true,
    description: 'Burns reactor fuel from the landing ships.',
  },
  {
    id: 'purifier',
    name: 'Purifier',
    cost: 70,
    terrain: ['ice', 'tundra', 'marsh'],
    crew: 1,
    inputs: { power: 2 },
    outputs: { water: 4 },
    upgradable: true,
    description: 'Melts and filters ice into water.',
  },
  {
    id: 'hydroponics',
    name: 'Hydroponics',
    cost: 100,
    terrain: ['plains', 'marsh', 'highlands'],
    crew: 1,
    inputs: { power: 2, water: 2 },
    outputs: { food: 4 },
    bonus: { neighbor: 'purifier', perNeighbor: { food: 1 }, max: 1 },
    upgradable: true,
    description: 'Grows food under lamps. +1 food next to a purifier.',
  },
  {
    id: 'harvester',
    name: 'Harvester',
    cost: 60,
    terrain: ['forest'],
    crew: 1,
    inputs: {},
    outputs: { biomass: 3 },
    upgradable: false,
    description: 'Gathers fallen caps and spore-flesh without cutting. Works only while the Weave tolerates you.',
  },
  {
    id: 'mine',
    name: 'Mine',
    cost: 50,
    terrain: ['rock', 'crater', 'volcanic'],
    crew: 2,
    inputs: { power: 2 },
    outputs: { ore: 4 },
    bonus: { neighbor: 'mine', perNeighbor: { ore: 1 }, max: 2 },
    upgradable: true,
    description: 'Digs ore out of rock. +1 ore per neighbouring mine, up to +2.',
  },
  {
    id: 'smelter',
    name: 'Smelter',
    cost: 120,
    terrain: ['plains', 'highlands', 'dust', 'tundra', 'volcanic'],
    crew: 2,
    inputs: { power: 3, ore: 4 },
    outputs: { alloy: 2 },
    upgradable: true,
    description: 'Turns ore into alloy.',
  },
  {
    id: 'fabricator',
    name: 'Fabricator',
    cost: 200,
    terrain: ['plains', 'highlands', 'dust', 'tundra'],
    crew: 3,
    inputs: { power: 3, alloy: 2 },
    outputs: { parts: 1 },
    upgradable: true,
    description: 'Machines alloy into parts, needed for automation.',
  },
  {
    id: 'biolab',
    name: 'Bio-lab',
    cost: 150,
    terrain: ['plains', 'marsh'],
    crew: 2,
    inputs: { power: 2, biomass: 4 },
    outputs: { medicine: 2 },
    upgradable: true,
    description: 'Distils medicines from Weave biomass.',
  },
  {
    id: 'habitat',
    name: 'Habitat',
    cost: 60,
    terrain: ['plains', 'highlands', 'dust', 'tundra'],
    crew: 0,
    inputs: {},
    outputs: {},
    housing: 6,
    upgradable: false,
    description: 'Homes for 6 colonists.',
  },
  {
    id: 'depot',
    name: 'Trade depot',
    cost: 60,
    terrain: ['plains', 'highlands', 'dust', 'tundra'],
    crew: 1,
    inputs: {},
    outputs: {},
    tradeCapacity: 10,
    upgradable: true,
    description: 'Buys and sells goods on the colony market, following your market orders.',
  },
  {
    id: 'outpost',
    name: 'Outpost',
    cost: 120,
    terrain: ['plains', 'highlands', 'dust', 'marsh', 'tundra', 'volcanic', 'crater', 'rock', 'ice'],
    crew: 0,
    inputs: {},
    outputs: {},
    upgradable: false,
    description: 'A claim office far from home. Land near it is priced from here instead of from your capital.',
  },
  {
    id: 'extractor',
    name: 'Extractor',
    cost: 200,
    terrain: ['plains', 'highlands', 'dust', 'marsh', 'tundra', 'volcanic', 'crater', 'rock', 'ice'],
    crew: 2,
    inputs: { power: 3 },
    outputs: {},
    upgradable: true,
    deposit: true,
    description: 'Works a surveyed rare deposit: crystal, helium-3 or rare earths, 2 a season.',
  },
  {
    id: 'hall',
    name: 'Hall',
    cost: 300,
    terrain: ['plains'],
    crew: 0,
    inputs: {},
    outputs: {},
    housing: 4,
    upgradable: false,
    description: 'The seat of a founding house. Houses 4 colonists and brings 1 influence a season. Taken, not built.',
  },
  // Organs of the Weave, grown on its forest when you play it. Costs are in biomass.
  {
    id: 'heart',
    name: 'Heart',
    cost: 0,
    terrain: ['forest'],
    crew: 0,
    inputs: {},
    outputs: {},
    upgradable: false,
    description: 'The heart of the Weave. If it burns, the Weave dies.',
  },
  {
    id: 'spore_tower',
    name: 'Spore tower',
    cost: 70,
    terrain: ['forest'],
    crew: 0,
    inputs: {},
    outputs: {},
    upgradable: false,
    description: '+2 spores a year. The newcomers within 3 hexes breathe its spores and become Touched. Keeps a cut-off lobe loyal.',
  },
  {
    id: 'digester',
    name: 'Digesting stalks',
    cost: 40,
    terrain: ['forest'],
    crew: 0,
    inputs: {},
    outputs: {},
    upgradable: false,
    description: '+6 biomass a year.',
  },
  {
    id: 'den',
    name: 'Creature den',
    cost: 80,
    terrain: ['forest'],
    crew: 0,
    inputs: {},
    outputs: {},
    upgradable: false,
    description: 'Grows creatures that overgrow holdings and guard the forest within 2 hexes. Houses that clear forest next to it lose troops.',
  },
];

export const BUILDINGS = Object.fromEntries(BUILDING_LIST.map((b) => [b.id, b])) as Record<
  BuildingId,
  BuildingDef
>;
