import { isMember } from './federation';
import { warsOf } from './war';
import { WAR } from '../data/war';
import { houseDefs } from './houses';
import { startingOrders } from './market';
import { faction, holdings, newFaction, player } from './factions';
import { claimStart } from './land';
import { prepareLanding } from './mapgen';
import { BUILDINGS, type BuildingId } from '../data/buildings';

import { FACTIONS } from '../data/factions';
import { LAW_EFFECTS } from '../data/laws';
import { POLITICS } from '../data/politics';
import { newFamily, randomFamily, rivalFamilySeason, succeed } from './dynasty';
import { aggression } from './temper';
import { charById, houseEffects } from './family';
import { governorInfluence } from './court';
import { distance, neighbors, toCoord } from './hex';
import type { Character, Faction, GameState } from './state';

const P = POLITICS.rivals;

/**
 * Seats the four rival houses on the map, away from the player's buildings
 * and each other. Each lands like you: a hall for its ship, the same first
 * buildings, colonists, credits and stores, and a founding family whose head
 * holds the house's founding belief.
 */
export function newRivals(state: GameState, rand: () => number) {
  const { width, height } = state;
  const coord = (i: number) => toCoord(i, width);
  const mine = state.tiles.flatMap((t, i) => (t.building || t.road ? [i] : []));
  const seats: number[] = [];
  const openAround = (i: number) => {
    const c = coord(i);
    let n = 0;
    state.tiles.forEach((t, k) => {
      if (t.terrain !== 'forest' && !t.owner && distance(c, coord(k)) <= 4) n++;
    });
    return n;
  };
  for (const house of houseDefs(state)) {
    let seat = -1;
    // Relax the spacing until a hex fits.
    for (const [fromYou, fromOthers] of [[12, 10], [9, 8], [6, 5], [4, 3], [2, 1]]) {
      const options = state.tiles.flatMap((t, i) => {
        const c = coord(i);
        if (t.terrain !== 'plains' || t.building || t.road || t.owner) return [];
        if (c.col < 1 || c.row < 1 || c.col > width - 2 || c.row > height - 2) return [];
        if (distance(c, coord(player(state).capital)) < fromYou) return [];
        if (mine.some((m) => distance(c, coord(m)) < 3)) return [];
        if (seats.some((s) => distance(c, coord(s)) < fromOthers)) return [];
        // Room to grow: not walled in by forest or someone else's land.
        if (openAround(i) < P.openAroundSeat * (fromOthers >= 5 ? 1 : 0.5)) return [];
        return [i];
      });
      if (options.length) {
        seat = options[Math.floor(rand() * options.length)];
        break;
      }
    }
    const r = newFaction(house.id, 'house', house.name, house.color, true, seat);
    state.factions[house.id] = r;
    state.federation.push(house.id);
    if (seat >= 0) {
      seats.push(seat);
      // The same ground you landed on: open neighbours, rock and ice in reach.
      const terrain = state.tiles.map((t) => t.terrain);
      const held = (i: number) => !!(state.tiles[i].owner || state.tiles[i].building || state.tiles[i].road || state.tiles[i].terrain === 'forest');
      prepareLanding(terrain, seat, width, height, held);
      terrain.forEach((t, i) => (state.tiles[i].terrain = t));
      placeHolding(state, house.id, seat, 'hall');
      // Landed like you: the hall is its ship, with the same first buildings and stores.
      const around = neighbors(seat, width, height).filter((n) => !state.tiles[n].building && !state.tiles[n].road && !state.tiles[n].owner);
      const rules = FACTIONS.house;
      for (const b of rules.startingBuildings) {
        const n = around.find((i) => BUILDINGS[b].terrain.includes(state.tiles[i].terrain));
        if (n === undefined) continue;
        around.splice(around.indexOf(n), 1);
        placeHolding(state, house.id, n, b);
      }
      state.tiles[seat].stock = { ...rules.startingStock };
      claimStart(state, house.id);
    }
    newFamily(state, rand, randomFamily(rand, house.belief), house.id);
    r.credits = FACTIONS.house.startingCredits;
    r.population = FACTIONS.house.startingPopulation;
    r.influence = POLITICS.startingInfluence;
    r.orders = startingOrders();
    // Facing the Weave, they come down armed; among houses, they recruit as they grow.
    const troops = Math.round(P.startingTroops + aggression(state, house.id) * P.troopsPerAggression);
    r.army.troops = player(state).kind === 'weave' ? troops : Math.round(troops * P.landedTroopShare);
  }
}

export function placeHolding(state: GameState, id: string, index: number, kind: BuildingId) {
  const t = state.tiles[index];
  t.owner = id;
  t.building = kind;
  t.tier = 'manual';
}

/** A rival house's record, if it is still in the game. */
export function rival(state: GameState, houseId: string): Faction | undefined {
  const f = faction(state, houseId);
  return f && f.id !== state.playerId && !f.gone ? f : undefined;
}

export function rivalHead(state: GameState, houseId: string): Character | undefined {
  return charById(state, faction(state, houseId)?.headId ?? null);
}

/**
 * Council seats, counted the same for every member: 1, plus wealth, land,
 * influence and halls taken from others, less any scandal; at most the cap.
 */
export function seats(state: GameState, fid: string): number {
  const f = state.factions[fid];
  if (!f || f.gone || f.kind !== 'house' || !isMember(state, fid)) return 0;
  let land = 0;
  let halls = 0;
  state.tiles.forEach((t, i) => {
    if (t.owner !== fid) return;
    land++;
    if (t.building === 'hall' && i !== f.capital) halls++;
  });
  const n =
    1 +
    Math.floor(Math.max(0, f.credits) / POLITICS.creditsPerSeat) +
    Math.floor(land / POLITICS.landPerSeat) +
    Math.floor(Math.max(0, f.influence) / POLITICS.influencePerSeat) +
    halls -
    (f.scandal > 0 ? P.scandalSeats : 0);
  return Math.max(1, Math.min(POLITICS.seatCap, n));
}

export function rivalSeats(state: GameState, houseId: string): number {
  return rival(state, houseId) ? seats(state, houseId) : 0;
}

/** Halls the player has taken. */
export function hallsHeld(state: GameState, fid: string = state.playerId): number {
  return state.tiles.filter((t, i) => t.building === 'hall' && t.owner === fid && i !== state.factions[fid]?.capital).length;
}

export function playerSeats(state: GameState): number {
  return seats(state, state.playerId);
}

/** Influence a house earns a season: a base, its diplomacy (with its minister), halls taken and governors. */
export function influenceIncome(state: GameState, fid: string = state.playerId): number {
  const diplomacy = charById(state, state.factions[fid]?.headId ?? null) ? houseEffects(state, fid).skills.diplomacy : 0;
  return POLITICS.influenceBase + Math.floor(diplomacy / POLITICS.influencePerDiplomacy) + hallsHeld(state, fid) * POLITICS.influencePerHall + governorInfluence(state, fid);
}

/** Colonists a house won't take from work for its army. */
function keepAtWork(f: Faction): number {
  return Math.max(P.keepColonists, Math.ceil((f.population + f.army.troops) * P.workShare));
}

/** Troops a house wants: its head's temper, growing with its colony. */
export function troopTarget(state: GameState, houseId: string): number {
  const grown = Math.min(1, holdings(state, houseId).length / P.fullTroopsAt);
  return Math.round((P.startingTroops + aggression(state, houseId) * P.troopsPerAggression) * grown);
}

/**
 * One season for the rival houses and the council's purse: income, troops,
 * scandals fading, heads aging and dying. Returns news lines.
 */
export function rivalSeason(state: GameState, rand: () => number): string[] {
  const news: string[] = [];
  const dividend = LAW_EFFECTS.dividendPerSeat[state.laws.tax] ?? 0;
  if (dividend && playerSeats(state)) {
    const paid = dividend * playerSeats(state);
    player(state).credits += paid;
    news.push(`The council paid you ${paid} credits from the trade tax.`);
  }
  for (const house of houseDefs(state)) {
    const r = rival(state, house.id);
    if (!r) continue;
    const seats = rivalSeats(state, house.id);
    // Income comes from its colony's season; here it gets its dividend and pays its troops.
    r.credits += dividend * seats - r.army.troops * P.troopUpkeep;
    // Troops are colonists taken from work, as yours are; at war a house wants more of them.
    const target = Math.round(troopTarget(state, house.id) * (warsOf(state, house.id).length ? WAR.ai.atWarTroops : 1));
    if (r.army.troops < target && r.credits > P.recruitAbove) {
      const n = Math.max(0, Math.min(3, target - r.army.troops, r.population - keepAtWork(r)));
      r.army.troops += n;
      r.population -= n;
      r.credits -= n * P.troopCost;
    }
    if (r.credits < 0) {
      // Broke houses send troops home.
      const n = Math.min(r.army.troops, Math.ceil(-r.credits / P.troopCost));
      r.army.troops -= n;
      r.population += n;
      r.credits += n * P.troopCost;
    }
    if (r.scandal > 0) r.scandal -= 1;
    r.influence = Math.min(POLITICS.maxInfluence, r.influence + influenceIncome(state, house.id));
    news.push(...rivalFamilySeason(state, house.id, rand));
  }
  // Your house, when the computer plays it, keeps troops by the same rule (you pay them in the war season).
  const you = player(state);
  if (you.ai && you.kind === 'house') {
    const target = Math.round(troopTarget(state, you.id) * (warsOf(state, you.id).length ? WAR.ai.atWarTroops : 1));
    const n = Math.max(0, Math.min(3, target - you.army.troops, you.population - keepAtWork(you)));
    if (n && you.credits > P.recruitAbove) {
      you.army.troops += n;
      you.population -= n;
      you.credits -= n * WAR.troopCredits;
    }
  }
  const income = influenceIncome(state);
  player(state).influence = Math.min(POLITICS.maxInfluence, player(state).influence + income);
  return news;
}

/** The head of a rival house dies (by plot or by the Weave): the heir takes over. Returns the news line. */
export function killRivalHead(state: GameState, houseId: string, rand: () => number): string {
  const lead = charById(state, rival(state, houseId)!.headId)!;
  lead.died = state.turn;
  return succeed(state, houseId, lead, rand);
}
