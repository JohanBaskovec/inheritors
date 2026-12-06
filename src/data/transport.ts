// Links between sites. Goods crossing roads count against the network's
// freight capacity, which is set by its weakest link. Power travels free.

export type RoadId = 'road' | 'rail';

export interface RoadDef {
  id: RoadId;
  name: string;
  /** Credits to build, or to upgrade from the previous kind. */
  cost: number;
  /** Goods per season a network can move between its sites, if this is its weakest link. */
  capacity: number;
  upgradesTo?: RoadId;
  description: string;
}

export const ROADS: Record<RoadId, RoadDef> = {
  road: {
    id: 'road',
    name: 'Road',
    cost: 10,
    capacity: 10,
    upgradesTo: 'rail',
    description: 'Links buildings that are not next to each other. Carries 10 goods per season.',
  },
  rail: {
    id: 'rail',
    name: 'Rail',
    cost: 40,
    capacity: 30,
    description: 'Carries 30 goods per season.',
  },
};
