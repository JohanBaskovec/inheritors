// The other founding houses. In Phase 3 they become full AI rivals with
// dynasties and agendas; for now they offer contracts and remember how you
// kept them.

export interface HouseDef {
  id: string;
  name: string;
  /** Goods this house tends to trade, most likely first. */
  wants: string[];
}

export const HOUSES: HouseDef[] = [
  { id: 'okafor', name: 'House Okafor', wants: ['alloy', 'parts', 'ore'] },
  { id: 'lindqvist', name: 'House Lindqvist', wants: ['food', 'water', 'alloy'] },
  { id: 'sato', name: 'House Sato', wants: ['parts', 'alloy', 'food'] },
  { id: 'demir', name: 'House Demir', wants: ['ore', 'water', 'food'] },
];

export const HOUSE_BY_ID = Object.fromEntries(HOUSES.map((h) => [h.id, h]));
