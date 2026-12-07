import { houseDef } from './houses';
import { RESOURCES, type ResourceId } from '../data/resources';
import { sees, visible } from './fog';
import { BUILDINGS, type BuildingId } from '../data/buildings';
import { COLONISTS } from '../data/colonists';
import { FACTIONS } from '../data/factions';
import { type Product } from '../data/houses';
import { AI } from '../data/ai';
import { POLITICS } from '../data/politics';
import { ROADS } from '../data/transport';
import { actionCount, build, buildCost, buildRoad, canUpgrade, claim, inPlaceActions, roadCost, salvage, setOrder, survey, upgrade, upgradeCost, upgradeRoad, type ActionResult } from './actions';
import { villageBlock } from './clans';
import { neighbors } from './hex';
import { holdings } from './factions';
import { centreDistance, centres, claimCost, claimPrice } from './land';
import { DEPOSITS } from '../data/deposits';
import { knows, rareGood } from './deposits';
import { tradePrice } from './market';
import { findNetworks, networkOf, networkStock, totalStock } from './network';
import { housing, recipeAt } from './recipe';
import type { GameState, MarketOrder, Stock } from './state';

/**
 * The computer's hand for a house. It plays with the same actions as you
 * (build, roads, rail, market orders) and reads only what you can read: its
 * own buildings, its stores, and the map. Each season, before the colony
 * works, it fixes what is short (power, food, homes, trade) and then grows
 * the lines of production its agenda favours.
 */

type Plan = { made: Stock; used: Stock; crew: number; trade: number };
const plans = new WeakMap<GameState, Map<string, { at: number; plan: Plan }>>();

/** What a faction's buildings would make and use if every one ran, and the crew they need. Kept until the next action. */
export function colonyPlan(s: GameState, fid: string): Plan {
  let byFaction = plans.get(s);
  if (!byFaction) plans.set(s, (byFaction = new Map()));
  const known = byFaction.get(fid);
  if (known && known.at === actionCount) return known.plan;
  const plan = workOutPlan(s, fid);
  byFaction.set(fid, { at: actionCount, plan });
  return plan;
}

function workOutPlan(s: GameState, fid: string): Plan {
  const made: Stock = {};
  const used: Stock = {};
  let crew = 0;
  let trade = 0;
  s.tiles.forEach((t, i) => {
    if (!t.building || t.owner !== fid || t.paused) return;
    const r = recipeAt(s, i);
    crew += r.crew;
    trade += r.tradeCapacity;
    for (const [k, v] of Object.entries(r.outputs)) made[k as keyof Stock] = (made[k as keyof Stock] ?? 0) + v;
    for (const [k, v] of Object.entries(r.inputs)) used[k as keyof Stock] = (used[k as keyof Stock] ?? 0) + v;
  });
  return { made, used, crew, trade };
}

const spare = (p: ReturnType<typeof colonyPlan>, r: keyof Stock) => (p.made[r] ?? 0) - (p.used[r] ?? 0);

/** The next building one line of production needs. */
function nextFor(product: Product, p: ReturnType<typeof colonyPlan>): BuildingId {
  switch (product) {
    case 'alloy':
      return spare(p, 'ore') < BUILDINGS.smelter.inputs.ore! ? 'mine' : 'smelter';
    case 'parts':
      return spare(p, 'alloy') < BUILDINGS.fabricator.inputs.alloy! ? nextFor('alloy', p) : 'fabricator';
    case 'food':
      return spare(p, 'water') < BUILDINGS.hydroponics.inputs.water! ? 'purifier' : 'hydroponics';
  }
}

export function focusOf(state: GameState, fid: string): Product[] {
  return houseDef(state, fid)?.focus ?? ['alloy'];
}

/** Credits a house keeps back for its troops' pay. */
export function reserveOf(s: GameState, fid: string): number {
  return AI.reserve + s.factions[fid].army.troops * POLITICS.rivals.troopUpkeep * AI.upkeepSeasons;
}

/**
 * What the colony wants built, most pressing first. The planner places the
 * first it can; one it can't place (no rock in reach, say) gives way to the
 * next, and food is always the last resort.
 */
export function wants(s: GameState, fid: string): BuildingId[] {
  const f = s.factions[fid];
  const p = colonyPlan(s, fid);
  const homes = housing(s, FACTIONS[f.kind].baseHousing, fid);
  const foodNeed = Math.ceil(f.population * COLONISTS.foodPerColonist);
  const count = (id: BuildingId) => s.tiles.filter((t) => t.building === id && t.owner === fid).length;
  const freeCrew = f.population - p.crew;
  const focus = linesOf(s, fid, p);
  const out: BuildingId[] = [];
  const want = (id: BuildingId) => {
    if (!out.includes(id)) out.push(id);
  };
  if (spare(p, 'power') < 0) want('generator');
  if (!count('depot')) want('depot');
  // One working line of its first product before anything else.
  const first = focus[0];
  if (first !== 'food' && !(p.made[first] ?? 0)) want(nextFor(first, p));
  // Feed everyone, then grow.
  if ((p.made.food ?? 0) < foodNeed + (first === 'food' ? AI.foodToSell : 0) && freeCrew >= 1) want(nextFor('food', p));
  // Births need everyone fed, from its farms or its stores, and free homes.
  const fed = (p.made.food ?? 0) >= foodNeed || (totalStock(s, fid).food ?? 0) >= foodNeed * AI.foodSeasonsKept;
  if (f.population >= homes - 1 && fed) want('habitat');
  if (freeCrew < 2) return out;
  if (spare(p, 'power') < AI.spareStart) want('generator');
  // Enough depots for what it sells.
  const selling = (p.made.alloy ?? 0) - (p.used.alloy ?? 0) + (p.made.parts ?? 0) + Math.max(0, spare(p, 'food') - foodNeed);
  if (selling > p.trade) want('depot');
  // A rare deposit it has found, in reach: worked before anything else grows.
  const deposit = s.tiles.some((t, i) => !t.building && rareGood(s, i) !== null && knows(s, i, fid) && (!t.owner || t.owner === fid));
  if (deposit && f.credits >= reserveOf(s, fid) + buildCost(s, 'extractor', fid) + AI.extractorMargin && inReach(s, fid, 'extractor')) want('extractor');
  // Grow its products in turn, the one it has least of first; food if nothing else fits.
  const amount = (x: Product) => (x === 'food' ? spare(p, 'food') - foodNeed : (p.made[x] ?? 0) * (x === 'parts' ? AI.partsWeight : 1));
  for (const x of [...focus].sort((a, b) => amount(a) - amount(b))) want(nextFor(x, p));
  want(nextFor('food', p));
  return out;
}

/** Whether there is land in reach for a building, whatever it costs. */
function inReach(s: GameState, fid: string, id: BuildingId): boolean {
  return place(s, fid, id, { budget: Infinity, probe: true }) !== null;
}

/** Its agenda's lines of production that it can build here; food if none. */
export function linesOf(s: GameState, fid: string, p = colonyPlan(s, fid)): Product[] {
  const lines = focusOf(s, fid).filter((x) => (x === 'food' ? true : (p.made[x] ?? 0) > 0 || inReach(s, fid, nextFor(x, p))));
  return lines.length ? lines : ['food'];
}

/** The building the colony wants most, or null to wait. */
export function decide(s: GameState, fid: string): BuildingId | null {
  return wants(s, fid)[0] ?? null;
}

/** How a hex suits a building, as hexes of road it is worth: known rich ground counts for, known poor ground against. */
function groundValue(s: GameState, i: number, id: BuildingId, fid: string): number {
  const t = s.tiles[i];
  if (!DEPOSITS.appliesTo.includes(id) || !t.rich || !knows(s, i, fid)) return 0;
  return t.rich === 'rich' ? AI.richWorth : -AI.richWorth;
}

/**
 * Builds a building next to the faction's main network, laying roads toward
 * the ground it needs, claiming the land on the way. Searches outward over
 * its own empty land and open land it may claim: it never passes through
 * another faction's hexes, villages or forest. Of the hexes that fit, it
 * takes the nearest, unless known rich ground lies a little farther.
 */
export function place(
  s: GameState,
  fid: string,
  id: BuildingId,
  opts: { from?: number[]; maxRoad?: number; budget?: number; probe?: boolean } = {},
): GameState | null {
  const def = BUILDINGS[id];
  const f = s.factions[fid];
  const nets = opts.from ? [] : findNetworks(s, fid);
  const net = nets.find((n) => n.tiles.has(f.capital)) ?? nets[0];
  if (!net && !opts.from) return null;
  const from = new Set(opts.from ?? net!.tiles);
  const budget = opts.budget ?? f.credits - reserveOf(s, fid);
  const maxRoad = opts.maxRoad ?? AI.maxRoad;
  // It plans only on ground it can see.
  const sight = visible(s, fid);
  const fits = (n: number) => def.terrain.includes(s.tiles[n].terrain) && (!def.deposit || (rareGood(s, n) !== null && knows(s, n, fid)));
  const prev = new Map<number, number>();
  const roads = new Map<number, number>();
  const queue = [...from];
  const seen = new Set(from);
  let best = -1;
  let bestScore = -Infinity;
  let nearest = Infinity;
  for (let q = 0; q < queue.length; q++) {
    const i = queue[q];
    const here = from.has(i) ? -1 : roads.get(i)!;
    // Past the nearest fit by more than rich ground is worth: stop looking.
    if (here + 1 > Math.min(maxRoad, nearest + AI.richWorth)) break;
    for (const n of neighbors(i, s.width, s.height)) {
      const t = s.tiles[n];
      if (seen.has(n) || (sight && !sight.has(n)) || t.building || t.road || (t.owner && t.owner !== fid) || t.terrain === 'forest' || villageBlock(s, n)) continue;
      seen.add(n);
      prev.set(n, i);
      roads.set(n, here + 1);
      if (fits(n)) {
        nearest = Math.min(nearest, here + 1);
        const score = groundValue(s, n, id, fid) - (here + 1);
        if (score > bestScore) {
          bestScore = score;
          best = n;
        }
      }
      queue.push(n);
    }
  }
  if (best < 0) return null;
  // The road out from the network, nearest hex first, so each claim touches land already held.
  const path: number[] = [];
  for (let p = prev.get(best)!; !from.has(p); p = prev.get(p)!) path.unshift(p);
  const land = [...path, best].reduce((sum, k) => sum + claimCost(s, k, fid), 0);
  const cost = buildCost(s, id, fid) + path.length * roadCost(s, 'road', fid) + land;
  if (budget < cost) return null;
  // Only asking whether there is room: answer without building.
  if (opts.probe) return s;
  let next = s;
  for (const p of path) {
    const r = buildRoad(next, p, fid);
    if (!r.ok) return null;
    next = r.state;
  }
  const r = build(next, best, id, fid);
  return r.ok ? r.state : null;
}

const ok = (s: GameState, r: ActionResult) => (r.ok ? r.state : s);

/** Its buildings worth mechanizing, most crew saved first: those still worked by hand. */
function upgradeCandidates(s: GameState, fid: string): number[] {
  return s.tiles
    .flatMap((t, i) => (t.owner === fid && t.building && t.tier === 'manual' && AI.mechanize.includes(t.building) ? [i] : []))
    .sort((a, b) => BUILDINGS[s.tiles[b].building!].crew - BUILDINGS[s.tiles[a].building!].crew || a - b);
}

/** Whether a house has the credits to spare for mechanizing. */
function wantsUpgrade(s: GameState, fid: string): number | null {
  // Short of hands, mechanizing is how it grows; otherwise only once it is established.
  const crewBound = s.factions[fid].population <= colonyPlan(s, fid).crew;
  if (holdings(s, fid).length < AI.upgradeFromBuildings && !crewBound) return null;
  const i = upgradeCandidates(s, fid)[0];
  if (i === undefined) return null;
  const cost = upgradeCost(s, i)!;
  const parts = focusOf(s, fid).includes('parts') ? 0 : cost.parts * tradePrice(s.market, 'parts');
  return s.factions[fid].credits >= reserveOf(s, fid) + cost.credits + parts + AI.upgradeMargin ? i : null;
}

/** Mechanizes one building, if it has the parts there and the power to spare. */
function upgradeStep(s: GameState, fid: string): GameState {
  const i = wantsUpgrade(s, fid);
  if (i === null || canUpgrade(s, i, fid)) return s;
  const p = colonyPlan(s, fid);
  const power = BUILDINGS[s.tiles[i].building!].inputs.power ?? 0;
  if (spare(p, 'power') < power) return s;
  return ok(s, upgrade(s, i, fid));
}

/** The orders a house keeps on the market: sell what it makes for sale, keep what it needs. */
function wantedOrders(s: GameState, fid: string): Partial<Record<'alloy' | 'parts' | 'food' | 'ore' | 'water', MarketOrder>> {
  const f = s.factions[fid];
  const p = colonyPlan(s, fid);
  const focus = linesOf(s, fid, p);
  const out: Partial<Record<'alloy' | 'parts' | 'food' | 'ore' | 'water', MarketOrder>> = {};
  // Raw goods it makes beyond what its own buildings use are for sale, past a couple of seasons' worth.
  for (const r of ['ore', 'water'] as const) out[r] = (p.made[r] ?? 0) > (p.used[r] ?? 0) ? sellOrder(r, (p.used[r] ?? 0) * AI.foodSeasonsKept) : HOLD;
  out.alloy = sellOrder('alloy', focus.includes('parts') && (p.used.alloy ?? 0) > 0 ? AI.alloyKept : 0);
  const parts = AI.partsForUpgrade;
  if (focus.includes('parts')) out.parts = sellOrder('parts', parts);
  else {
    // Buy machine parts for mechanizing, up to what one upgrade takes.
    const i = wantsUpgrade(s, fid);
    const net = i === null ? null : networkOf(s, i);
    const have = net ? (networkStock(s, net.buildings).parts ?? 0) : 0;
    out.parts = i !== null && have < parts ? buyOrder('parts', parts) : HOLD;
  }
  // Surplus food is sold by every house, past a few seasons of meals; a house that can't feed itself buys them.
  const meals = Math.ceil(f.population * COLONISTS.foodPerColonist);
  out.food = (p.made.food ?? 0) < meals ? buyOrder('food', meals * AI.foodSeasonsKept) : sellOrder('food', meals * AI.foodSeasonsKept);
  return out;
}

const HOLD: MarketOrder = {};

/** Sells everything over `keep`, but not for less than a share of the good's base price. */
function sellOrder(r: ResourceId, keep: number): MarketOrder {
  return { sell: { limit: Math.max(1, Math.round(RESOURCES[r].market!.basePrice * AI.sellFloor)), perSeason: 0, stock: keep } };
}

/** Buys up to `upTo` in store, but not for more than a share of the good's base price. */
function buyOrder(r: ResourceId, upTo: number): MarketOrder {
  return { buy: { limit: Math.round(RESOURCES[r].market!.basePrice * AI.buyCeiling), perSeason: 0, stock: upTo } };
}

const FOR_SALE = ['alloy', 'parts', 'food'] as const;
const RARE_GOODS = ['crystal', 'helium3', 'rare_earths'] as const;

/** A site holding goods for sale that no depot there can ship: they can't reach one over full roads. */
function strandedSite(s: GameState, fid: string): number[] | null {
  const full = (s.factions[fid].lastReport?.freight ?? []).filter((fr) => fr.used >= fr.capacity);
  if (!full.length) return null;
  for (const net of findNetworks(s, fid)) {
    // Only where its roads ran full last season.
    if (net.sites.length < 2 || !full.some((fr) => fr.roads.some((r) => net.tiles.has(r)))) continue;
    for (const site of net.sites) {
      if (site.some((i) => s.tiles[i].building === 'depot')) continue;
      const goods = site.reduce((sum, i) => sum + FOR_SALE.reduce((g, r) => g + (s.tiles[i].stock[r] ?? 0), 0), 0);
      if (goods >= AI.strandedGoods) return site;
    }
  }
  return null;
}

/** A house's moves for the season, on a copy. Returns the state after them. */
export function aiTurn(state: GameState, fid: string): GameState {
  const s = structuredClone(state);
  aiMoves(s, fid);
  return s;
}

/** A house's moves for the season, made on `state` itself. */
export function aiMoves(state: GameState, fid: string) {
  inPlaceActions(() => movesOn(state, fid));
}

function movesOn(state: GameState, fid: string): GameState {
  let s = state;
  const f = s.factions[fid];
  if (!f || (f.population <= 0 && !findNetworks(s, fid).length)) return s;
  // Rare goods it digs up are all for sale.
  const made = colonyPlan(s, fid).made;
  const rare = Object.fromEntries(RARE_GOODS.filter((r) => made[r]).map((r) => [r, sellOrder(r, 0)]));
  for (const [r, order] of Object.entries({ ...wantedOrders(s, fid), ...rare }) as [keyof typeof f.orders, MarketOrder][]) {
    const have = s.factions[fid].orders[r];
    if (JSON.stringify(have ?? {}) !== JSON.stringify(order)) s = ok(s, setOrder(s, r, order, fid));
  }
  // Roads full last season: lay rail on that network.
  const report = s.factions[fid].lastReport;
  for (const fr of report?.freight ?? []) {
    if (fr.used < fr.capacity) continue;
    for (const i of fr.roads) if (s.tiles[i].road === 'road' && ROADS.road.upgradesTo) s = ok(s, upgradeRoad(s, i, fid));
  }
  // Goods stranded behind full roads: a depot where they are.
  const stranded = strandedSite(s, fid);
  if (stranded) s = place(s, fid, 'depot', { from: stranded, maxRoad: 0, budget: s.factions[fid].credits - AI.reserve }) ?? s;
  // Short of power, everything stalls: a generator comes first, from the troops' pay if need be.
  if (spare(colonyPlan(s, fid), 'power') < 0) s = place(s, fid, 'generator', { budget: s.factions[fid].credits - AI.reserve }) ?? s;
  // Hungry colonists come before troop pay, and before any credits kept back.
  const plan = colonyPlan(s, fid);
  if ((plan.made.food ?? 0) < Math.ceil(s.factions[fid].population * COLONISTS.foodPerColonist) && s.factions[fid].population > plan.crew) {
    s = place(s, fid, nextFor('food', plan), { budget: s.factions[fid].credits }) ?? s;
  }
  const blocked = new Set<BuildingId>();
  for (let tries = 0; tries < AI.buildsPerSeason; tries++) {
    let placed = false;
    const power = spare(colonyPlan(s, fid), 'power');
    for (const want of wants(s, fid)) {
      // Power first for anything that would go without it.
      const id = want !== 'generator' && power < (BUILDINGS[want].inputs.power ?? 0) ? 'generator' : want;
      if (blocked.has(id)) continue;
      const next = place(s, fid, id);
      if (next) {
        s = next;
        placed = true;
        break;
      }
      blocked.add(id);
    }
    if (!placed) break;
  }
  s = outpostStep(s, fid);
  s = surveyStep(s, fid);
  s = salvageStep(s, fid);
  return upgradeStep(s, fid);
}

/** Hexes within reach of its land: the ones it can think about. */
function nearLand(s: GameState, fid: string, reach: number): number[] {
  const dist = new Map<number, number>();
  const queue: number[] = [];
  s.tiles.forEach((t, i) => {
    if (t.owner === fid) {
      dist.set(i, 0);
      queue.push(i);
    }
  });
  for (let q = 0; q < queue.length; q++) {
    const i = queue[q];
    const d = dist.get(i)!;
    if (d >= reach) continue;
    for (const n of neighbors(i, s.width, s.height)) {
      if (dist.has(n)) continue;
      dist.set(n, d + 1);
      queue.push(n);
    }
  }
  return [...dist.keys()].sort((a, b) => a - b);
}

/** Surveys the unknown ground nearest its land, one hex a season, when it has credits to spare. */
function surveyStep(s: GameState, fid: string): GameState {
  if (s.factions[fid].credits < reserveOf(s, fid) + DEPOSITS.surveyCost + AI.surveyMargin) return s;
  const from = centres(s, fid);
  const d = new Map(nearLand(s, fid, AI.surveyReach).filter((i) => s.tiles[i].terrain !== 'forest' && !knows(s, i, fid) && sees(s, i, fid)).map((i) => [i, centreDistance(s, i, fid, from)]));
  const target = [...d.keys()].sort((a, b) => d.get(a)! - d.get(b)! || a - b)[0];
  return target === undefined ? s : ok(s, survey(s, target, fid));
}

/** Strips a wreck it has found on or next to its land. */
function salvageStep(s: GameState, fid: string): GameState {
  const spare = () => s.factions[fid].credits - reserveOf(s, fid);
  for (const i of nearLand(s, fid, 1)) {
    if (s.tiles[i].rare !== 'wreck' || !knows(s, i, fid)) continue;
    if (s.tiles[i].owner !== fid && spare() >= claimPrice(s, i, fid) + DEPOSITS.salvageCost) s = ok(s, claim(s, i, fid));
    if (s.tiles[i].owner === fid && spare() >= DEPOSITS.salvageCost) s = ok(s, salvage(s, i, fid));
  }
  return s;
}

/** Its land stretching far from every centre: an outpost on its farthest empty hex, so claims there come cheap. */
function outpostStep(s: GameState, fid: string): GameState {
  if (s.factions[fid].credits < reserveOf(s, fid) + buildCost(s, 'outpost', fid) + AI.outpostMargin) return s;
  let best = -1;
  let far = AI.outpostAt - 1;
  const from = centres(s, fid);
  s.tiles.forEach((t, i) => {
    if (t.owner !== fid || t.building || t.road || !BUILDINGS.outpost.terrain.includes(t.terrain)) return;
    const d = centreDistance(s, i, fid, from);
    if (d > far) {
      far = d;
      best = i;
    }
  });
  return best < 0 ? s : ok(s, build(s, best, 'outpost', fid));
}
