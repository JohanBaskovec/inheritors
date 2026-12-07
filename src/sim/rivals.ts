import { houseDef, houseDefs } from './houses';
import { startingOrders } from './market';
import { faction, holdings, newFaction, player } from './factions';
import { claimStart } from './land';
import { prepareLanding } from './mapgen';
import { BUILDINGS, type BuildingId } from '../data/buildings';

import { FACTIONS } from '../data/factions';
import { LAW_EFFECTS } from '../data/laws';
import { POLITICS } from '../data/politics';
import { yearlyDeathChance } from './dynasty';
import { ageOf, charById, chronicle, effectiveSkills, fullName, head } from './family';
import { distance, neighbors, toCoord } from './hex';
import { makePerson } from './people';
import type { Character, Faction, GameState } from './state';

const P = POLITICS.rivals;

function addPerson(state: GameState, house: string, age: number, rand: () => number, parent?: Character): Character {
  const c: Character = { ...makePerson(state, house, age, rand), id: state.nextCharId++ };
  if (parent) c.parents = [parent.id];
  state.characters.push(c);
  return c;
}

/**
 * Seats the four rival houses on the map, away from the player's buildings
 * and each other. Each lands like you: a hall for its ship, the same first
 * buildings, colonists, credits and stores. Also gives each house a head and
 * an heir.
 */
export function newRivals(state: GameState, rand: () => number) {
  const { width, height } = state;
  const coord = (i: number) => toCoord(i, width);
  const mine = state.tiles.flatMap((t, i) => (t.building || t.road ? [i] : []));
  const seats: number[] = [];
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
        return [i];
      });
      if (options.length) {
        seat = options[Math.floor(rand() * options.length)];
        break;
      }
    }
    const r = newFaction(house.id, 'house', house.name, house.color, true, seat);
    state.factions[house.id] = r;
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
    const lead = addPerson(state, house.id, 35 + Math.floor(rand() * 26), rand);
    const heir = addPerson(state, house.id, Math.max(4, ageOf(lead, state.turn) - 22 - Math.floor(rand() * 8)), rand, lead);
    r.headId = lead.id;
    r.heirId = heir.id;
    r.credits = FACTIONS.house.startingCredits;
    r.population = FACTIONS.house.startingPopulation;
    r.influence = POLITICS.startingInfluence;
    r.orders = startingOrders();
    // Facing the Weave, they come down armed; among houses, they recruit as they grow.
    const troops = Math.round(P.startingTroops + house.aggression * P.troopsPerAggression);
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
  return f && f.id !== state.playerId ? f : undefined;
}

export function rivalHead(state: GameState, houseId: string): Character | undefined {
  return charById(state, faction(state, houseId)?.headId ?? null);
}

/**
 * Council seats, counted as for you: 1, plus wealth, buildings and halls taken
 * from others, less any scandal; at most the cap.
 */
export function rivalSeats(state: GameState, houseId: string): number {
  const r = rival(state, houseId);
  if (!r) return 0;
  const held = holdings(state, houseId);
  const halls = held.filter((h) => h.kind === 'hall' && h.index !== r.capital).length;
  const n = 1 + Math.floor(Math.max(0, r.credits) / POLITICS.creditsPerSeat) + Math.floor(held.length / POLITICS.buildingsPerSeat) + halls - (r.scandal > 0 ? P.scandalSeats : 0);
  return Math.max(1, Math.min(POLITICS.seatCap, n));
}

/** Halls the player has taken. */
export function hallsHeld(state: GameState): number {
  return state.tiles.filter((t) => t.building === 'hall' && t.owner === state.playerId).length;
}

export function playerSeats(state: GameState): number {
  const buildings = state.tiles.filter((t) => t.building && t.owner === state.playerId).length;
  const n = 1 + Math.floor(Math.max(0, player(state).credits) / POLITICS.creditsPerSeat) + Math.floor(buildings / POLITICS.buildingsPerSeat) + hallsHeld(state);
  return Math.min(POLITICS.seatCap, n);
}

export function influenceIncome(state: GameState): number {
  const h = head(state);
  const diplomacy = h ? effectiveSkills(h).diplomacy : 0;
  return POLITICS.influenceBase + Math.floor(diplomacy / POLITICS.influencePerDiplomacy) + hallsHeld(state) * POLITICS.influencePerHall;
}

/** How much a house wants troops: its agenda and its head's temper. */
export function aggression(state: GameState, houseId: string): number {
  const h = rivalHead(state, houseId);
  let a = houseDef(state, houseId).aggression;
  for (const t of h?.traits ?? []) a += t === 'ruthless' || t === 'ambitious' ? 0.15 : t === 'kind' || t === 'content' ? -0.1 : 0;
  return Math.max(0, Math.min(1, a));
}

/** Troops a house wants: its agenda and temper, growing with its colony. */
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
  if (dividend) {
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
    const target = troopTarget(state, house.id);
    if (r.army.troops < target && r.credits > P.recruitAbove) {
      const n = Math.min(3, target - r.army.troops);
      r.army.troops += n;
      r.credits -= n * P.troopCost;
    }
    if (r.credits < 0) {
      // Broke houses disband troops.
      const n = Math.min(r.army.troops, Math.ceil(-r.credits / P.troopCost));
      r.army.troops -= n;
      r.credits += n * P.troopCost;
    }
    if (r.scandal > 0) r.scandal -= 1;

    const lead = charById(state, r.headId)!;
    if (rand() < yearlyDeathChance(lead, ageOf(lead, state.turn)) / 4) {
      news.push(killRivalHead(state, house.id, rand));
    } else {
      const heir = charById(state, r.heirId ?? null);
      if (heir && heir.died === null && rand() < yearlyDeathChance(heir, ageOf(heir, state.turn)) / 4) {
        heir.died = state.turn;
        r.heirId = addPerson(state, house.id, Math.max(2, ageOf(lead, state.turn) - 24), rand, lead).id;
      }
    }
  }
  const income = influenceIncome(state);
  player(state).influence = Math.min(POLITICS.maxInfluence, player(state).influence + income);
  return news;
}

/** The head of a rival house dies; the heir takes over and a new heir is named. Returns the news line. */
export function killRivalHead(state: GameState, houseId: string, rand: () => number): string {
  const r = rival(state, houseId)!;
  const house = houseDef(state, houseId);
  const lead = charById(state, r.headId)!;
  lead.died = state.turn;
  let heir = charById(state, r.heirId ?? null);
  if (!heir || heir.died !== null) heir = addPerson(state, houseId, Math.max(18, ageOf(lead, state.turn) - 25), rand, lead);
  r.headId = heir.id;
  r.heirId = addPerson(state, houseId, Math.max(2, ageOf(heir, state.turn) - 22 - Math.floor(rand() * 8)), rand, heir).id;
  const o = state.houses[houseId];
  if (o) o.opinion = Math.round(o.opinion * P.opinionKeptOnSuccession);
  const line = `${fullName(state, lead)} of ${house.name} died at ${ageOf(lead, state.turn)}. ${fullName(state, heir)} leads the house now.`;
  chronicle(state, line);
  return line;
}
