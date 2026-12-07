// What lies in the ground: richness and rare finds. First guesses to tune.

import type { BuildingId } from './buildings';
import type { TerrainId } from './terrain';

export type Richness = 'poor' | 'rich';
export type RareId = 'crystal' | 'helium3' | 'rare_earths' | 'wreck';

export interface RareDef {
  id: RareId;
  name: string;
  /** Ground it turns up in. */
  terrain: TerrainId[];
  /** How many on a 48 × 32 map. */
  count: number;
  description: string;
}

export const DEPOSITS = {
  /** What richness does to the output of the buildings below. */
  richness: { poor: 0.75, rich: 1.5 } as Record<Richness, number>,
  /** Richness noise above which a hex is rich, and below which it is poor. */
  richAbove: 0.6,
  poorBelow: 0.4,
  /** Buildings that draw on the ground, so richness matters to them. */
  appliesTo: ['mine', 'purifier', 'hydroponics', 'extractor'] as BuildingId[],
  /** Rare goods an extractor makes each season, before richness and automation. */
  extractorOutput: 2,
  /** Surveying a hex reveals it and the hexes this close to it. */
  surveyCost: 25,
  surveyRadius: 1,
  /** What a wreck gives when salvaged, once. */
  salvageCost: 40,
  salvageCredits: 250,
  salvageParts: 3,
  rare: {
    crystal: { id: 'crystal', name: 'Crystal', terrain: ['crater', 'rock'], count: 6, description: 'Clear, humming crystal from an old impact.' },
    helium3: { id: 'helium3', name: 'Helium-3', terrain: ['dust', 'ice'], count: 6, description: 'Helium-3 trapped in the dust and ice by the solar wind.' },
    rare_earths: { id: 'rare_earths', name: 'Rare earths', terrain: ['volcanic', 'highlands'], count: 6, description: 'A seam of rare earth metals.' },
    wreck: {
      id: 'wreck',
      name: 'Wreck',
      terrain: ['plains', 'highlands', 'dust', 'marsh', 'tundra', 'volcanic', 'crater', 'rock', 'ice'],
      count: 5,
      description: 'The broken hull of a ship from an earlier, lost expedition.',
    },
  } as Record<RareId, RareDef>,
  /** What salvage crews find in the wrecks, in turn. */
  wreckLore: [
    "The ship's log ends mid-sentence, the day the Weave's spores reached the air filters.",
    'Crew quarters, empty. Someone scratched a map of the forest into the bulkhead, with a circle around its heart.',
    'A cargo hold full of seed vaults, every one of them sprouted and long dead.',
    'The bridge recorder still plays: a captain ordering the forest burned, then, a year later, ordering it left alone.',
    'Their colours are ones no house remembers. Whoever they were, they came long before you.',
  ],
};
