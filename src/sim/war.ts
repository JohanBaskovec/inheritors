import { houseDef, houseDefs } from './houses';
import { holdings, player } from './factions';
import { releaseIfEmpty } from './land';
import { allyStrength } from './clans';
import { BUILDINGS } from '../data/buildings';
import { DYNASTY } from '../data/dynasty';

import { WAR } from '../data/war';
import type { ActionResult } from './actions';
import { changeOpinion } from './contracts';
import type { Effect } from './effects';
import { handleDeath } from './events';
import { ageOf, charById, chronicle, effectiveSkills, fullName, livingFamily } from './family';
import { distance, toCoord } from './hex';
import { totalStock } from './network';
import { rival } from './rivals';
import { aggression } from './temper';
import type { GameState, PendingEvent, War } from './state';

const clone = (s: GameState) => structuredClone(s);
const fail = (error: string): ActionResult => ({ ok: false, error });

export function warWith(state: GameState, houseId: string): War | undefined {
  return state.wars.find((w) => w.houseId === houseId);
}

/** Multiplier from the commander's war skill. */
export function command(state: GameState): number {
  const c = charById(state, player(state).army.commanderId);
  return c && c.died === null ? 1 + effectiveSkills(c).war * WAR.commandPerWar : 1;
}

/** The army's fighting strength in the field, with its commander. */
export function fieldStrength(state: GameState): number {
  return (player(state).army.troops + player(state).army.drones * WAR.droneStrength + allyStrength(state)) * command(state);
}

/** What guards your buildings: everything, unless the army is away at a siege (drones stay home then). */
export function homeStrength(state: GameState): number {
  const a = player(state).army;
  return a.target === null ? fieldStrength(state) : a.drones * WAR.droneStrength;
}

export function canRecruit(state: GameState, n: number): string | null {
  if (player(state).credits < n * WAR.troopCredits) return `Costs ${n * WAR.troopCredits} credits, you have ${player(state).credits}`;
  if (player(state).population - n * WAR.troopColonists < 1) return 'Not enough colonists';
  return null;
}

/** Turns colonists into troops. */
export function recruit(state: GameState, n: number): ActionResult {
  const error = canRecruit(state, n);
  if (error) return fail(error);
  const next = clone(state);
  player(next).credits -= n * WAR.troopCredits;
  player(next).population -= n * WAR.troopColonists;
  player(next).army.troops += n;
  return { ok: true, state: next };
}

export function canBuildDrones(state: GameState, n: number): string | null {
  if (player(state).credits < n * WAR.droneCredits) return `Costs ${n * WAR.droneCredits} credits, you have ${player(state).credits}`;
  const parts = totalStock(state).parts ?? 0;
  if (parts < n * WAR.droneParts) return `Needs ${n * WAR.droneParts} machine parts, you have ${parts}`;
  return null;
}

/** Security drones: cost machine parts, take no colonists and stay home to guard during sieges. */
export function buildDrones(state: GameState, n: number): ActionResult {
  const error = canBuildDrones(state, n);
  if (error) return fail(error);
  const next = clone(state);
  player(next).credits -= n * WAR.droneCredits;
  let parts = n * WAR.droneParts;
  for (const t of next.tiles) {
    const take = Math.min(parts, t.stock.parts ?? 0);
    if (take) {
      t.stock.parts! -= take;
      parts -= take;
    }
  }
  player(next).army.drones += n;
  return { ok: true, state: next };
}

/** Sends troops home as colonists, or scraps drones. */
export function disband(state: GameState, kind: 'troops' | 'drones', n: number): ActionResult {
  if (player(state).army[kind] < n) return fail(`You have ${player(state).army[kind]} ${kind}`);
  const next = clone(state);
  player(next).army[kind] -= n;
  if (kind === 'troops') player(next).population += n * WAR.troopColonists;
  if (player(next).army.troops + player(next).army.drones === 0) player(next).army.target = null;
  return { ok: true, state: next };
}

/** Adults of the family who can lead the army. */
export function commanders(state: GameState) {
  return livingFamily(state).filter((c) => ageOf(c, state.turn) >= DYNASTY.adultAge && (c.fate !== 'robot' || state.laws.undying !== 'none'));
}

export function setCommander(state: GameState, id: number | null): ActionResult {
  if (id !== null && !commanders(state).some((c) => c.id === id)) return fail('They cannot lead the army');
  const next = clone(state);
  player(next).army.commanderId = id;
  return { ok: true, state: next };
}

export function canDeclareWar(state: GameState, houseId: string): string | null {
  if (!rival(state, houseId)) return 'No such house';
  if (warWith(state, houseId)) return 'Already at war';
  if ((state.truces[houseId] ?? 0) > state.turn) return `Truce until season ${state.truces[houseId]}`;
  if (state.claims.includes(houseId)) return null;
  if (state.laws.war !== 'open') return 'You need a claim on them (the law allows wars on claims only)';
  if (player(state).influence < WAR.noClaimInfluence) return `Without a claim, war costs ${WAR.noClaimInfluence} influence; you have ${player(state).influence}`;
  return null;
}

export function declareWar(state: GameState, houseId: string): ActionResult {
  const error = canDeclareWar(state, houseId);
  if (error) return fail(error);
  const next = clone(state);
  const house = houseDef(state, houseId);
  if (next.claims.includes(houseId)) {
    next.claims = next.claims.filter((h) => h !== houseId);
  } else {
    player(next).influence -= WAR.noClaimInfluence;
    for (const h of houseDefs(state)) if (h.id !== houseId) changeOpinion(next, h.id, WAR.noClaimOpinion);
  }
  next.houses[houseId].opinion = Math.min(next.houses[houseId].opinion, WAR.warOpinion);
  next.wars.push({ houseId, since: next.turn, score: 0, attacker: 'player' });
  chronicle(next, `Your house declared war on ${house.name}.`);
  return { ok: true, state: next };
}

export function canBesiege(state: GameState, index: number): string | null {
  const owner = state.tiles[index].owner;
  if (!owner || !state.tiles[index].building) return 'Not a rival holding';
  if (!warWith(state, owner)) return `You are not at war with ${houseDef(state, owner).name}`;
  if (player(state).army.troops + player(state).army.drones === 0) return 'You have no army';
  if (player(state).army.target === index) return 'Already besieging it';
  return null;
}

/** Marches the army to a rival holding. Each season of war, it fights a siege battle there. */
export function besiege(state: GameState, index: number): ActionResult {
  const error = canBesiege(state, index);
  if (error) return fail(error);
  const next = clone(state);
  player(next).army.target = index;
  player(next).army.siege = 0;
  return { ok: true, state: next };
}

export function recall(state: GameState): ActionResult {
  if (player(state).army.target === null) return fail('The army is already home');
  const next = clone(state);
  player(next).army.target = null;
  player(next).army.siege = 0;
  return { ok: true, state: next };
}

/** What a house would accept to end a war now. */
export function peaceTerms(state: GameState, houseId: string) {
  const w = warWith(state, houseId);
  if (!w) return null;
  const seasons = state.turn - w.since;
  const tribute = Math.round(rival(state, houseId)!.credits * WAR.tributeShare);
  return {
    white: w.score >= 0 || (w.score >= WAR.whitePeaceScore && seasons >= WAR.whitePeaceAfter),
    tribute: w.score >= WAR.tributeScore ? tribute : null,
    yieldCost: WAR.demandTribute,
  };
}

/** Ends a war: no more battles, a truce, and a little goodwill. */
export function endWar(state: GameState, houseId: string, how: string) {
  state.wars = state.wars.filter((w) => w.houseId !== houseId);
  state.truces[houseId] = state.turn + WAR.truceSeasons;
  changeOpinion(state, houseId, WAR.peaceOpinion);
  const t = player(state).army.target;
  if (t !== null && (state.tiles[t].owner === houseId || state.tiles[t].owner === null)) {
    player(state).army.target = null;
    player(state).army.siege = 0;
  }
  chronicle(state, `Peace with ${houseDef(state, houseId).name}: ${how}.`);
}

export function makePeace(state: GameState, houseId: string, terms: 'white' | 'tribute' | 'yield'): ActionResult {
  const t = peaceTerms(state, houseId);
  if (!t) return fail('Not at war with them');
  if (terms === 'white' && !t.white) return fail('They think they can still win');
  if (terms === 'tribute' && t.tribute === null) return fail(`They won't pay until the war goes better for you`);
  if (terms === 'yield' && player(state).credits < t.yieldCost) return fail(`Costs ${t.yieldCost} credits, you have ${player(state).credits}`);
  const next = clone(state);
  if (terms === 'tribute') {
    player(next).credits += t.tribute!;
    rival(next, houseId)!.credits -= t.tribute!;
    endWar(next, houseId, `they paid ${t.tribute} credits`);
  } else if (terms === 'yield') {
    player(next).credits -= t.yieldCost;
    rival(next, houseId)!.credits += t.yieldCost;
    endWar(next, houseId, `you paid ${t.yieldCost} credits`);
  } else {
    endWar(next, houseId, 'neither side gained');
  }
  return { ok: true, state: next };
}

// ---------- The season ----------

const lossShare = ([lo, hi]: [number, number], rand: () => number) => lo + rand() * (hi - lo);
const luck = (rand: () => number) => 1 + WAR.luck * (rand() * 2 - 1);

function loseArmy(state: GameState, share: number) {
  player(state).army.troops -= Math.round(player(state).army.troops * share);
  player(state).army.drones -= Math.round(player(state).army.drones * share);
}

function commanderRisk(state: GameState, lost: boolean, rand: () => number, news: string[]) {
  const c = charById(state, player(state).army.commanderId);
  if (!c || c.died !== null) return;
  if (rand() < (lost ? WAR.commanderDeathIfLost : WAR.commanderDeath)) {
    c.died = state.turn;
    player(state).army.commanderId = null;
    news.push(`${fullName(state, c)} fell in battle.`);
    handleDeath(state, c, news);
  }
}

function capture(state: GameState, index: number, war: War, news: string[]) {
  const r = rival(state, war.houseId)!;
  const tile = state.tiles[index];
  const holding = { index, kind: tile.building! };
  tile.owner = state.playerId;
  tile.tier = 'manual';
  tile.road = null;
  tile.stock = {};
  war.score += holding.kind === 'hall' ? WAR.score.hallCapture : WAR.score.capture;
  const loot = Math.round(r.credits * (holding.kind === 'hall' ? WAR.hallLoot : WAR.loot));
  r.credits -= loot;
  player(state).credits += loot;
  player(state).army.target = null;
  player(state).army.siege = 0;
  const line = `Your army took ${houseDef(state, war.houseId).name}'s ${BUILDINGS[holding.kind].name.toLowerCase()} and ${loot} credits of loot.`;
  chronicle(state, line);
  news.push(line);
}

function siegeBattle(state: GameState, war: War, rand: () => number, news: string[]) {
  const index = player(state).army.target!;
  const r = rival(state, war.houseId)!;
  const holding = holdings(state, war.houseId).find((x) => x.index === index);
  if (!holding) {
    player(state).army.target = null;
    return;
  }
  const house = houseDef(state, war.houseId);
  const defence = r.army.troops * (holding.kind === 'hall' ? WAR.hallDefence : WAR.defence);
  const won = fieldStrength(state) * luck(rand) > defence * luck(rand);
  if (won) {
    loseArmy(state, r.army.troops ? lossShare(WAR.winnerLoss, rand) : 0);
    r.army.troops -= Math.round(r.army.troops * lossShare(WAR.loserLoss, rand));
    player(state).army.siege += 1;
    war.score += WAR.score.battleWon;
    const need = holding.kind === 'hall' ? WAR.hallSiegeWins : WAR.siegeWins;
    news.push(`Siege of ${house.name}'s ${BUILDINGS[holding.kind].name.toLowerCase()}: a victory (${Math.min(player(state).army.siege, need)} of ${need}).`);
    if (player(state).army.siege >= need) capture(state, index, war, news);
  } else {
    loseArmy(state, lossShare(WAR.loserLoss, rand));
    r.army.troops -= Math.round(r.army.troops * lossShare(WAR.winnerLoss, rand));
    war.score += WAR.score.battleLost;
    news.push(`Siege of ${house.name}'s ${BUILDINGS[holding.kind].name.toLowerCase()}: your army was thrown back.`);
  }
  commanderRisk(state, !won, rand, news);
}

function raid(state: GameState, war: War, rand: () => number, news: string[]) {
  const r = rival(state, war.houseId)!;
  const house = houseDef(state, war.houseId);
  const hall = r.capital >= 0 && state.tiles[r.capital].owner === r.id ? r.capital : (holdings(state, r.id)[0]?.index ?? player(state).capital);
  const coord = (i: number) => toCoord(i, state.width);
  const targets = state.tiles
    .flatMap((t, i) => (t.building && t.owner === state.playerId ? [i] : []))
    .sort((a, b) => distance(coord(a), coord(hall)) - distance(coord(b), coord(hall)))
    .slice(0, 3);
  if (!targets.length) return;
  const target = targets[Math.floor(rand() * targets.length)];
  const name = BUILDINGS[state.tiles[target].building!].name.toLowerCase();
  const home = homeStrength(state);
  const repelled = home * WAR.defence * luck(rand) >= r.army.troops * luck(rand);
  const armyHome = player(state).army.target === null;
  if (repelled) {
    r.army.troops -= Math.round(r.army.troops * lossShare(WAR.loserLoss, rand));
    if (home > 0) loseArmy(state, lossShare(WAR.winnerLoss, rand) * (armyHome ? 1 : 0.5));
    war.score += WAR.score.raidRepelled;
    news.push(`${house.name} raided your ${name}; your guards drove them off.`);
  } else {
    r.army.troops -= Math.round(r.army.troops * lossShare(WAR.winnerLoss, rand));
    if (home > 0) loseArmy(state, lossShare(WAR.loserLoss, rand) * (armyHome ? 1 : 0.5));
    const tile = state.tiles[target];
    tile.building = null;
    tile.tier = 'manual';
    tile.stock = {};
    delete tile.paused;
    releaseIfEmpty(state, target);
    war.score += WAR.score.raidLost;
    player(state).mood = Math.max(0, player(state).mood - 5);
    const line = `${house.name} raided and burned your ${name}.`;
    chronicle(state, line);
    news.push(line);
  }
  if (armyHome && home > 0) commanderRisk(state, !repelled, rand, news);
}

function warCard(state: GameState, title: string, text: string, houseId: string, choices: PendingEvent['choices']): PendingEvent {
  const card: PendingEvent = { id: state.nextEventId++, defId: 'war', title, text, subjectId: rival(state, houseId)!.headId, choices };
  state.events.push(card);
  return card;
}

/**
 * One season of war: upkeep, siege battles, rival raids, rivals declaring
 * war or offering terms. Returns news lines.
 */
export function warSeason(state: GameState, rand: () => number): string[] {
  const news: string[] = [];
  const a = player(state).army;
  const upkeep = a.troops * WAR.troopUpkeep + a.drones * WAR.droneUpkeep;
  if (upkeep) {
    if (player(state).credits >= upkeep) {
      player(state).credits -= upkeep;
    } else {
      // Unpaid troops go home; unpaid drones are left to rust.
      const deserters = Math.ceil((upkeep - player(state).credits) / WAR.troopUpkeep);
      const left = Math.min(a.troops, deserters);
      a.troops -= left;
      player(state).population += left;
      if (left < deserters) a.drones = Math.max(0, a.drones - (deserters - left));
      player(state).credits = 0;
      news.push(`Unpaid, ${left} troops went home.`);
    }
  }
  if (a.troops + a.drones === 0) a.target = null;

  for (const war of [...state.wars]) {
    const house = houseDef(state, war.houseId);
    const r = rival(state, war.houseId)!;
    const target = a.target;
    if (target !== null && state.tiles[target].owner === war.houseId) siegeBattle(state, war, rand, news);
    if (state.gameOver) return news;
    const [lo, hi] = WAR.raidChance;
    if (r.army.troops >= WAR.raidMinTroops && rand() < lo + (hi - lo) * aggression(state, war.houseId)) raid(state, war, rand, news);
    if (state.gameOver) return news;
    war.score = Math.max(-100, Math.min(100, war.score));
    const pending = state.events.some((e) => e.defId === 'war' && e.subjectId === r.headId);
    if (!pending && war.score >= WAR.offerScore) {
      const tribute = Math.round(r.credits * WAR.tributeShare);
      warCard(state, `${house.name} sues for peace`, `Beaten, ${house.name} offers ${tribute} credits to end the war.`, war.houseId, [
        { label: 'Accept', effects: [{ kind: 'peace', houseId: war.houseId, credits: tribute }] },
        { label: 'Fight on', effects: [{ kind: 'note', text: 'The war goes on' }] },
      ]);
    } else if (!pending && war.score <= WAR.demandScore) {
      warCard(state, `${house.name} demands tribute`, `Winning, ${house.name} will end the war for ${WAR.demandTribute} credits.`, war.houseId, [
        { label: 'Pay', effects: [{ kind: 'credits', amount: -WAR.demandTribute }, { kind: 'peace', houseId: war.houseId, credits: -WAR.demandTribute }] },
        { label: 'Refuse', effects: [{ kind: 'note', text: 'The war goes on' }] },
      ]);
    }
  }
  if (state.wars.length) player(state).mood = Math.max(0, player(state).mood + WAR.warMood);

  // Hostile, stronger houses with a cause declare war on you.
  for (const house of houseDefs(state)) {
    const r = rival(state, house.id);
    if (!r || warWith(state, house.id) || (state.truces[house.id] ?? 0) > state.turn) continue;
    const cause = state.grievances.includes(house.id) || state.laws.war === 'open';
    const hostile = (state.houses[house.id]?.opinion ?? 0) <= WAR.declareOpinion;
    const stronger = r.army.troops >= homeStrength(state) * WAR.declareStrength + 2;
    if (cause && hostile && stronger && rand() < WAR.declareChance * (0.5 + aggression(state, house.id))) {
      state.grievances = state.grievances.filter((h) => h !== house.id);
      state.wars.push({ houseId: house.id, since: state.turn, score: 0, attacker: house.id });
      const line = `${house.name} declared war on your house.`;
      chronicle(state, line);
      news.push(line);
      warCard(state, `${house.name} declares war`, `${house.name} marches with ${r.army.troops} troops. Raise troops, build drones, or buy peace.`, house.id, [
        { label: 'To arms', effects: [{ kind: 'note', text: 'Manage the war from the Houses tab' }] },
        { label: `Buy peace at once`, effects: [{ kind: 'credits', amount: -WAR.demandTribute }, { kind: 'peace', houseId: house.id, credits: -WAR.demandTribute }] },
      ]);
    }
  }
  return news;
}

export type PeaceEffect = Extract<Effect, { kind: 'peace' }>;
