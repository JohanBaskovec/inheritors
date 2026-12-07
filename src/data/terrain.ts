import type { Amounts, BuildingId } from './buildings';

export type TerrainId = 'plains' | 'highlands' | 'dust' | 'marsh' | 'tundra' | 'volcanic' | 'crater' | 'rock' | 'ice' | 'forest';

export interface TerrainDef {
  id: TerrainId;
  name: string;
  description: string;
  /** Extra output (or less, if negative) a building makes here each season, before automation. */
  yields?: Partial<Record<BuildingId, Amounts>>;
}

export const TERRAIN: Record<TerrainId, TerrainDef> = {
  plains: { id: 'plains', name: 'Plains', description: 'Flat ground. Most buildings go here.' },
  highlands: {
    id: 'highlands',
    name: 'Highlands',
    description: 'High, windswept ground. Generators catch the wind; crops grow poorly.',
    yields: { generator: { power: 1 }, hydroponics: { food: -1 } },
  },
  dust: {
    id: 'dust',
    name: 'Dust flats',
    description: 'Dry, open and bright. Generators make the most of the sun; nothing grows.',
    yields: { generator: { power: 2 } },
  },
  marsh: {
    id: 'marsh',
    name: 'Marsh',
    description: 'Wet, soft ground. Crops thrive and water is easy to draw, but heavy industry sinks.',
    yields: { hydroponics: { food: 1 }, purifier: { water: -1 } },
  },
  tundra: {
    id: 'tundra',
    name: 'Tundra',
    description: 'Cold ground over permafrost. Purifiers can thaw it for water; crops struggle.',
    yields: { purifier: { water: -1 } },
  },
  volcanic: {
    id: 'volcanic',
    name: 'Volcanic ground',
    description: 'Warm, cracked rock. Generators tap the heat below; mines find thin ore.',
    yields: { generator: { power: 4 }, mine: { ore: -1 } },
  },
  crater: {
    id: 'crater',
    name: 'Crater',
    description: 'An old impact scar. Mines dig out the metal it left behind; rare finds turn up here.',
  },
  rock: { id: 'rock', name: 'Rock', description: 'Ore deposits. Mines and outposts only.' },
  ice: { id: 'ice', name: 'Ice', description: 'Frozen water. Purifiers and outposts only.' },
  forest: {
    id: 'forest',
    name: 'Weave forest',
    description: 'Glowing stalks and caps: the body of the Weave. Harvesters can gather from it; clearing or burning it hurts the Weave.',
  },
};

export const TERRAIN_IDS = Object.keys(TERRAIN) as TerrainId[];
