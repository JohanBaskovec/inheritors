import type { Amounts, BuildingId } from './buildings';

/**
 * Factions are rule sets, not hardcoded families, so that later the Weave
 * can be a playable faction with different rules (see DESIGN.md).
 */
export interface FactionRules {
  id: string;
  name: string;
  kind: 'house' | 'weave';
  /** How much game time one of this faction's turns covers. */
  turnUnit: 'season' | 'year';
  startingCredits: number;
  /** Placed free at the landing site. */
  startingBuildings: BuildingId[];
  /** Goods stored at the landing site at the start. */
  startingStock: Amounts;
  startingPopulation: number;
  /** Homes in the landed ships, before any habitat is built. */
  baseHousing: number;
  buildable: BuildingId[];
  canBuildRoads: boolean;
  /** Whether it must claim land before building on it. */
  claimsLand: boolean;
}

export const FACTIONS: Record<string, FactionRules> = {
  house: {
    id: 'house',
    name: 'House Varga',
    kind: 'house',
    turnUnit: 'season',
    startingCredits: 600,
    startingBuildings: ['generator'],
    startingStock: { food: 30 },
    startingPopulation: 8,
    baseHousing: 10,
    buildable: ['generator', 'purifier', 'hydroponics', 'harvester', 'mine', 'smelter', 'fabricator', 'biolab', 'habitat', 'depot', 'outpost', 'extractor'],
    canBuildRoads: true,
    claimsLand: true,
  },
  weave: {
    id: 'weave',
    name: 'The Weave',
    kind: 'weave',
    turnUnit: 'year',
    startingCredits: 120,
    startingBuildings: [],
    startingStock: {},
    startingPopulation: 0,
    baseHousing: 0,
    buildable: ['spore_tower', 'digester', 'den'],
    canBuildRoads: false,
    claimsLand: false,
  },
};
