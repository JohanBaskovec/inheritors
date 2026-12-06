export type TerrainId = 'plains' | 'rock' | 'ice' | 'forest';

export interface TerrainDef {
  id: TerrainId;
  name: string;
  description: string;
}

export const TERRAIN: Record<TerrainId, TerrainDef> = {
  plains: { id: 'plains', name: 'Plains', description: 'Flat ground. Most buildings go here.' },
  rock: { id: 'rock', name: 'Rock', description: 'Ore deposits. Only mines can be built here.' },
  ice: { id: 'ice', name: 'Ice', description: 'Frozen water. Only purifiers can be built here.' },
  forest: {
    id: 'forest',
    name: 'Weave forest',
    description: 'Glowing stalks and caps: the body of the Weave. Harvesters can gather from it; clearing or burning it hurts the Weave.',
  },
};
