import type { BuildingId } from './buildings';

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
  buildable: BuildingId[];
  canBuildRoads: boolean;
}

export const FACTIONS: Record<string, FactionRules> = {
  house: {
    id: 'house',
    name: 'House Varga',
    kind: 'house',
    turnUnit: 'season',
    startingCredits: 500,
    startingBuildings: ['generator'],
    buildable: ['generator', 'mine', 'smelter', 'depot'],
    canBuildRoads: true,
  },
};
