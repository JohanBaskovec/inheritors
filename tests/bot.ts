import { player } from '../src/sim/factions';
// A simple greedy player used to check that the balance numbers work.
import { BUILDINGS, type BuildingId } from '../src/data/buildings';
import { ROADS } from '../src/data/transport';
import { COLONISTS } from '../src/data/colonists';
import { FACTIONS } from '../src/data/factions';
import type { TerrainId } from '../src/data/terrain';
import { build, buildRoad, setOrder, upgradeRoad } from '../src/sim/actions';
import { neighbors } from '../src/sim/hex';
import { claimCost } from '../src/sim/land';
import { findNetworks } from '../src/sim/network';
import { housing, recipeAt } from '../src/sim/recipe';
import type { GameState, Stock } from '../src/sim/state';
import { choiceBlocked, resolveEvent } from '../src/sim/events';
import { endTurn } from '../src/sim/turn';

/** What all buildings would make and use if every one ran. */
function plan(s: GameState) {
  const made: Stock = {};
  const used: Stock = {};
  let crew = 0;
  s.tiles.forEach((t, i) => {
    if (!t.building || t.owner !== s.playerId) return;
    const r = recipeAt(s, i);
    crew += r.crew;
    for (const [k, v] of Object.entries(r.outputs)) made[k as keyof Stock] = (made[k as keyof Stock] ?? 0) + v;
    for (const [k, v] of Object.entries(r.inputs)) used[k as keyof Stock] = (used[k as keyof Stock] ?? 0) + v;
  });
  return { made, used, crew };
}

/** Builds a building next to the landing network, laying roads toward the terrain it needs and claiming the land. */
function place(s: GameState, id: BuildingId): GameState | null {
  const terrain: TerrainId = BUILDINGS[id].terrain[0];
  const net = findNetworks(s).find((n) => n.tiles.has(player(s).capital));
  if (!net) return null;
  // Breadth-first search outward from the network over free tiles.
  const prev = new Map<number, number>();
  const queue = [...net.tiles];
  const seen = new Set(net.tiles);
  while (queue.length) {
    const i = queue.shift()!;
    for (const n of neighbors(i, s.width, s.height)) {
      const t = s.tiles[n];
      if (seen.has(n) || t.building || t.road || (t.owner && t.owner !== s.playerId) || t.terrain === 'forest') continue;
      seen.add(n);
      prev.set(n, i);
      if (t.terrain === terrain) {
        // Out from the network, so each hex claimed touches land already held.
        const path: number[] = [];
        for (let p = prev.get(n)!; !net.tiles.has(p); p = prev.get(p)!) path.unshift(p);
        const land = [...path, n].reduce((sum, k) => sum + claimCost(s, k, s.playerId), 0);
        const cost = BUILDINGS[id].cost + path.length * ROADS.road.cost + land;
        if (player(s).credits < cost) return null;
        for (const p of path) {
          const r = buildRoad(s, p);
          if (!r.ok) return null;
          s = r.state;
        }
        const r = build(s, n, id);
        return r.ok ? r.state : null;
      }
      queue.push(n);
    }
  }
  return null;
}

function decide(s: GameState): BuildingId | null {
  const { made, used, crew } = plan(s);
  const homes = housing(s, FACTIONS[player(s).kind].baseHousing);
  const foodNeed = Math.ceil(player(s).population * COLONISTS.foodPerColonist);
  const count = (id: BuildingId) => s.tiles.filter((t) => t.building === id && t.owner === s.playerId).length;
  const freeCrew = player(s).population - crew;
  if ((made.power ?? 0) < (used.power ?? 0)) return 'generator';
  // Income first: one working alloy chain.
  if (!count('depot')) return 'depot';
  if (!count('mine')) return 'mine';
  if (!count('smelter')) return 'smelter';
  // Then feed everyone, then grow.
  if ((made.food ?? 0) < foodNeed && freeCrew >= 1) {
    return (made.water ?? 0) < (used.water ?? 0) + 2 ? 'purifier' : 'hydroponics';
  }
  if (player(s).population >= homes - 1 && (made.food ?? 0) >= foodNeed + 1) return 'habitat';
  if (freeCrew < 2) return null;
  if ((made.power ?? 0) < (used.power ?? 0) + 3) return 'generator';
  if ((made.ore ?? 0) < (used.ore ?? 0) + 4) return 'mine';
  return 'smelter';
}

/** `beforeSeason` sees the state just before each season ends. */
export function playBot(seed: number, seasons: number, start: GameState, beforeSeason?: (s: GameState) => void): GameState {
  let s = start;
  const r = setOrder(s, 'alloy', { sell: { limit: 1, perSeason: 0, stock: 0 } });
  if (r.ok) s = r.state;
  for (let k = 0; k < seasons; k++) {
    // Event cards: take the first choice that can be taken.
    for (const e of [...s.events]) {
      // Council motions: abstain. Anything else: the first choice that can be taken.
      // Anything else: the cheapest choice that can be taken (the first, on a tie).
      const spend = (c: number) => e.choices[c].effects.reduce((sum, x) => sum + (x.kind === 'credits' && x.amount < 0 ? -x.amount : 0), 0);
      const open = e.choices.map((_, c) => c).filter((c) => !choiceBlocked(s, e.id, c));
      const pick = e.defId === 'council' ? e.choices.length - 1 : open.reduce((best, c) => (spend(c) < spend(best) ? c : best), open[0] ?? 0);
      const r = resolveEvent(s, e.id, Math.max(0, pick));
      if (r.ok) s = r.state;
    }
    // Roads full: upgrade the network's roads to rail.
    if (player(s).lastReport?.stopped.some((x) => x.reason.includes('roads full'))) {
      for (const f of player(s).lastReport!.freight) {
        for (const i of f.roads) {
          const r = upgradeRoad(s, i);
          if (r.ok) s = r.state;
        }
      }
    }
    for (let tries = 0; tries < 6; tries++) {
      const id = decide(s);
      if (!id) break;
      const next = place(s, id);
      if (!next) break;
      s = next;
    }
    // Enough depots for the alloy made.
    const { made } = plan(s);
    const capacity = s.tiles.reduce((sum, t, i) => sum + (t.building === 'depot' ? recipeAt(s, i).tradeCapacity : 0), 0);
    if ((made.alloy ?? 0) > capacity) s = place(s, 'depot') ?? s;
    beforeSeason?.(s);
    s = endTurn(s);
  }
  void seed;
  return s;
}
