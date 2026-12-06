// Goods and their properties. Balance numbers live here, not in code.

export type ResourceId = 'power' | 'ore' | 'alloy';

export interface ResourceDef {
  id: ResourceId;
  name: string;
  /** Power is a flow: it can't be stored between seasons. */
  storable: boolean;
  /** Price a trade depot gets per unit (fixed in Phase 0; dynamic market comes in Phase 1). */
  basePrice: number;
}

export const RESOURCES: Record<ResourceId, ResourceDef> = {
  power: { id: 'power', name: 'Power', storable: false, basePrice: 0 },
  ore: { id: 'ore', name: 'Ore', storable: true, basePrice: 0 },
  alloy: { id: 'alloy', name: 'Alloy', storable: true, basePrice: 40 },
};

export const RESOURCE_IDS = Object.keys(RESOURCES) as ResourceId[];
