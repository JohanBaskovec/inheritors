// Automation tiers: each step trades crews for power, parts and pollution.
// The Symbiotic tier (partnership with the Weave) arrives in Phase 4.

export type TierId = 'manual' | 'mechanized' | 'automated';

export interface TierDef {
  id: TierId;
  name: string;
  /** Multiplies the building's crew (rounded up). */
  crew: number;
  /** Multiplies power use (rounded). */
  power: number;
  /** Multiplies other inputs and all outputs (rounded). */
  output: number;
  /** Machine parts used up per season to keep it running. */
  upkeepParts: number;
  /** Pollution per season while running (the Weave will care, later). */
  pollution: number;
  /** Cost to upgrade to this tier: a share of the building's price plus machine parts. */
  upgrade?: { costFactor: number; parts: number };
  description: string;
}

export const TIER_LIST: TierDef[] = [
  {
    id: 'manual',
    name: 'Manual',
    crew: 1,
    power: 1,
    output: 1,
    upkeepParts: 0,
    pollution: 0,
    description: 'Colonist crews. Cheap, but needs workers.',
  },
  {
    id: 'mechanized',
    name: 'Mechanized',
    crew: 0.5,
    power: 1.5,
    output: 1.5,
    upkeepParts: 0,
    pollution: 1,
    upgrade: { costFactor: 0.5, parts: 2 },
    description: 'Half the crew, more power, 50% more output.',
  },
  {
    id: 'automated',
    name: 'Automated',
    crew: 0,
    power: 2,
    output: 2,
    upkeepParts: 1,
    pollution: 3,
    upgrade: { costFactor: 1, parts: 4 },
    description: 'Drones, no crew. Double output, double power, 1 machine part upkeep.',
  },
];

export const TIERS = Object.fromEntries(TIER_LIST.map((t) => [t.id, t])) as Record<TierId, TierDef>;

export function nextTier(id: TierId): TierDef | null {
  const i = TIER_LIST.findIndex((t) => t.id === id);
  return TIER_LIST[i + 1] ?? null;
}
