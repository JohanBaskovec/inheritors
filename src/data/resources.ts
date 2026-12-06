// Goods and their properties. Balance numbers live here, not in code.

export type ResourceId = 'power' | 'ore' | 'alloy' | 'parts' | 'water' | 'food' | 'biomass' | 'medicine';

export interface ResourceDef {
  id: ResourceId;
  name: string;
  /** Power is a flow: it can't be stored between seasons. */
  storable: boolean;
  /**
   * Colony market settings. Prices move with supply and demand: `volume` is how
   * much the rest of the colony buys and sells each season, so a small volume
   * means your trades move the price a lot.
   */
  market?: { basePrice: number; volume: number };
}

export const RESOURCES: Record<ResourceId, ResourceDef> = {
  power: { id: 'power', name: 'Power', storable: false },
  ore: { id: 'ore', name: 'Ore', storable: true, market: { basePrice: 8, volume: 40 } },
  alloy: { id: 'alloy', name: 'Alloy', storable: true, market: { basePrice: 40, volume: 30 } },
  parts: { id: 'parts', name: 'Machine parts', storable: true, market: { basePrice: 110, volume: 10 } },
  water: { id: 'water', name: 'Water', storable: true, market: { basePrice: 4, volume: 50 } },
  food: { id: 'food', name: 'Food', storable: true, market: { basePrice: 12, volume: 40 } },
  biomass: { id: 'biomass', name: 'Biomass', storable: true, market: { basePrice: 14, volume: 20 } },
  medicine: { id: 'medicine', name: 'Medicine', storable: true, market: { basePrice: 70, volume: 12 } },
};

export const RESOURCE_IDS = Object.keys(RESOURCES) as ResourceId[];
export const TRADE_IDS = RESOURCE_IDS.filter((r) => RESOURCES[r].market);
