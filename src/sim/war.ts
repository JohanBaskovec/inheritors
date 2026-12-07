import { aidFor, kin, pactsAtWar, pledged } from './diplomacy';
import { DIPLOMACY } from '../data/diplomacy';
import { warMinisterBonus } from './court';
import { houseDefs } from './houses';
import { holdings, player } from './factions';
import { releaseIfEmpty } from './land';
import { allyStrength } from './clans';
import { BUILDINGS } from '../data/buildings';
import { DYNASTY } from '../data/dynasty';
import { POLITICS } from '../data/politics';
import { WAR } from '../data/war';
import type { ActionResult } from './actions';
import { changeOpinion } from './contracts';
import type { Effect } from './effects';
import { handleDeath } from './events';
import { ageOf, charById, chronicle, effectiveSkills, fullName, livingFamily } from './family';
import { bound, isMember, leave, members, rejoin, rejoinBlocked, welcome } from './federation';
import { distance, neighbors, toCoord } from './hex';
import { totalStock } from './network';
import { inTruce, opinion, pairKey, shiftOpinion } from './relations';
import { aggression } from './temper';
import { knows, rareGood } from './deposits';
import { place } from './ai';
import { succeed } from './dynasty';
import type { Character, GameState, PendingEvent, War } from './state';

/**
 * War between any two factions. A war has two sides, each led by the
 * faction that started it or was attacked, with allies who joined. Each
 * season every army sent out fights a siege battle at the enemy holding it
 * marched on, and armies at home may raid. Members of the federation never
 * fight each other: a house leaves it first.
 */

const clone = (s: GameState) => structuredClone(s);
const fail = (error: string): ActionResult => ({ ok: false, error });

// ---------- Who fights whom ----------

export function inWar(w: War, fid: string): boolean {
  return w.attackers.includes(fid) || w.defenders.includes(fid);
}

/** The factions on the other side from `fid`. */
export function foesIn(w: War, fid: string): string[] {
  return w.attackers.includes(fid) ? w.defenders : w.defenders.includes(fid) ? w.attackers : [];
}

/** The leader of the side against `fid`. */
export function opponentOf(w: War, fid: string): string {
  return foesIn(w, fid)[0];
}

/** How the war is going for `fid`'s side, −100 to 100. */
export function scoreFor(w: War, fid: string): number {
  return w.defenders.includes(fid) ? -w.score : w.score;
}

function addScore(w: War, fid: string, n: number) {
  w.score = Math.max(-100, Math.min(100, w.score + (w.defenders.includes(fid) ? -n : n)));
}

export function warsOf(state: GameState, fid: string): War[] {
  return state.wars.filter((w) => inWar(w, fid));
}

/** The war in which two factions face each other, if any. */
export function atWar(state: GameState, a: string, b: string): War | undefined {
  return state.wars.find((w) => foesIn(w, a).includes(b));
}

/** Your war with a faction, if any. */
export function warWith(state: GameState, houseId: string): War | undefined {
  return atWar(state, state.playerId, houseId);
}

/** Every faction at war with `fid`. */
export function enemies(state: GameState, fid: string): Set<string> {
  return new Set(warsOf(state, fid).flatMap((w) => foesIn(w, fid)));
}

const nameOf = (state: GameState, fid: string) => (fid === state.playerId ? 'your house' : (state.factions[fid]?.name ?? fid));
const Name = (state: GameState, fid: string) => (fid === state.playerId ? 'Your house' : (state.factions[fid]?.name ?? fid));
const involvesYou = (state: GameState, w: War) => inWar(w, state.playerId);

// ---------- Armies ----------

/** The faction's commander, alive. */
export function commanderOf(state: GameState, fid: string = state.playerId): Character | undefined {
  const c = charById(state, state.factions[fid]?.army.commanderId ?? null);
  return c && c.died === null ? c : undefined;
}

/** Multiplier from the commander's war skill, and a minister of war's. */
export function command(state: GameState, fid: string = state.playerId): number {
  const c = commanderOf(state, fid);
  return (c ? 1 + effectiveSkills(c).war * WAR.commandPerWar : 1) + warMinisterBonus(state, fid);
}

/** The army's fighting strength in the field, with its commander (and, for you, allied clans). */
export function fieldStrength(state: GameState, fid: string = state.playerId): number {
  const a = state.factions[fid].army;
  return (a.troops + a.drones * WAR.droneStrength + (fid === state.playerId ? allyStrength(state) : 0)) * command(state, fid);
}

/** What guards a faction's buildings: everything, unless the army is away at a siege (drones stay home then). */
export function homeStrength(state: GameState, fid: string = state.playerId): number {
  const a = state.factions[fid].army;
  return a.target === null ? fieldStrength(state, fid) : a.drones * WAR.droneStrength;
}

/** What an army must beat to win a battle at a holding: its owner's home guard behind walls. */
export function defenceAt(state: GameState, index: number): number {
  const owner = state.tiles[index].owner;
  if (!owner || !state.factions[owner]) return 0;
  return homeStrength(state, owner) * (state.tiles[index].building === 'hall' ? WAR.hallDefence : WAR.defence);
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
    if (t.owner !== next.playerId) continue;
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

/** Adults of a house's family who can lead its army. */
export function commanders(state: GameState, fid: string = state.playerId) {
  return livingFamily(state, fid).filter((c) => ageOf(c, state.turn) >= DYNASTY.adultAge && (c.fate !== 'robot' || state.laws.undying !== 'none'));
}

export function setCommander(state: GameState, id: number | null): ActionResult {
  if (id !== null && !commanders(state).some((c) => c.id === id)) return fail('They cannot lead the army');
  const next = clone(state);
  player(next).army.commanderId = id;
  return { ok: true, state: next };
}

// ---------- Going to war ----------

/** A faction one can make war on: a house still in the game. */
function warrable(state: GameState, fid: string): boolean {
  const f = state.factions[fid];
  return !!f && !f.gone && f.kind === 'house';
}

export function canDeclareWar(state: GameState, houseId: string): string | null {
  if (houseId === state.playerId || !warrable(state, houseId)) return 'No such house';
  if (warWith(state, houseId)) return 'Already at war';
  if (inTruce(state, state.playerId, houseId)) return `Truce until season ${state.truces[pairKey(state.playerId, houseId)]}`;
  if (bound(state, state.playerId, houseId)) return 'Members of the federation never fight each other: leave it first';
  if (state.claims.includes(houseId)) return null;
  // Outside the federation, its law of war doesn't bind you.
  if (!isMember(state, state.playerId)) return null;
  if (state.laws.war !== 'open') return 'You need a claim on them (the law allows wars on claims only)';
  if (player(state).influence < WAR.noClaimInfluence) return `Without a claim, war costs ${WAR.noClaimInfluence} influence; you have ${player(state).influence}`;
  return null;
}

export function declareWar(state: GameState, houseId: string): ActionResult {
  const error = canDeclareWar(state, houseId);
  if (error) return fail(error);
  const next = clone(state);
  if (next.claims.includes(houseId)) {
    next.claims = next.claims.filter((h) => h !== houseId);
  } else if (isMember(next, next.playerId)) {
    player(next).influence -= WAR.noClaimInfluence;
    for (const h of houseDefs(state)) if (h.id !== houseId) changeOpinion(next, h.id, WAR.noClaimOpinion);
  }
  startWar(next, next.playerId, houseId, [], () => 0.5);
  return { ok: true, state: next };
}

/**
 * Starts a war: the defender's opinion of the attacker sinks, and if a
 * member of the federation was attacked by an outsider, the other members
 * are called to arms. Returns the war.
 */
export function startWar(state: GameState, attacker: string, defender: string, news: string[], rand: () => number): War {
  const war: War = { id: state.nextWarId++, attackers: [attacker], defenders: [defender], since: state.turn, score: 0 };
  state.wars.push(war);
  if (defender === state.playerId) state.grievances = state.grievances.filter((h) => h !== attacker);
  if (attacker === state.playerId) state.houses[defender].opinion = Math.min(state.houses[defender]?.opinion ?? 0, WAR.warOpinion);
  else shiftOpinion(state, defender, attacker, WAR.warOpinion - Math.max(WAR.warOpinion, opinion(state, defender, attacker)));
  const line = `${Name(state, attacker)} declared war on ${nameOf(state, defender)}.`;
  chronicle(state, line);
  news.push(line);
  callToArms(state, war, news, rand);
  pactsAtWar(state, war, news, rand);
  return war;
}

/** A member attacked by an outsider calls the other members to arms. The computer's houses answer as their heads would; you get a card. */
function callToArms(state: GameState, war: War, news: string[], rand: () => number) {
  const [attacker] = war.attackers;
  const [defender] = war.defenders;
  if (!isMember(state, defender) || isMember(state, attacker)) return;
  for (const m of members(state)) {
    if (m === defender || inWar(war, m) || atWar(state, m, defender)) continue;
    const f = state.factions[m];
    if (!f.ai) {
      const card: PendingEvent = {
        id: state.nextEventId++,
        defId: 'call',
        title: `${state.factions[defender].name} calls the federation to arms`,
        text: `${state.factions[attacker].name} has attacked ${state.factions[defender].name}. Every member is asked to stand with them.`,
        subjectId: state.factions[defender].headId,
        choices: [
          { label: 'Answer the call', effects: [{ kind: 'joinWar', warId: war.id }, { kind: 'opinion', houseId: defender, amount: POLITICS.federation.answeredOpinion }] },
          { label: 'Stay out of it', effects: [{ kind: 'opinion', houseId: defender, amount: POLITICS.federation.ignoredOpinion }] },
        ],
      };
      state.events.push(card);
      continue;
    }
    const lean = opinion(state, m, defender) / 100 - opinion(state, m, attacker) / 200;
    if (inTruce(state, m, attacker) || rand() >= 0.25 + aggression(state, m) * 0.5 + lean) {
      shiftOpinion(state, defender, m, POLITICS.federation.ignoredOpinion);
      continue;
    }
    joinWar(state, war, m, 'defenders');
    news.push(`${f.name} answered the call and stands with ${nameOf(state, defender)}.`);
  }
}

/** A faction joins one side of a war. */
export function joinWar(state: GameState, war: War, fid: string, side: 'attackers' | 'defenders') {
  if (inWar(war, fid)) return;
  war[side].push(fid);
  const leader = war[side][0];
  shiftOpinion(state, leader, fid, POLITICS.federation.answeredOpinion);
  for (const foe of war[side === 'attackers' ? 'defenders' : 'attackers']) shiftOpinion(state, foe, fid, WAR.warOpinion / 2);
  chronicle(state, `${Name(state, fid)} joined the war against ${state.factions[war[side === 'attackers' ? 'defenders' : 'attackers'][0]].name}.`);
}

// ---------- Sieges ----------

export function canBesiege(state: GameState, index: number): string | null {
  const owner = state.tiles[index].owner;
  if (!owner || owner === state.playerId || !state.tiles[index].building) return 'Not an enemy holding';
  if (!warWith(state, owner)) return `You are not at war with ${state.factions[owner]?.name ?? 'them'}`;
  if (player(state).army.troops + player(state).army.drones === 0) return 'You have no army';
  if (player(state).army.target === index) return 'Already besieging it';
  return null;
}

/** Marches the army to an enemy holding. Each season of war, it fights a siege battle there. */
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

// ---------- Peace ----------

/** What the other side would accept to end your war with a faction now. */
export function peaceTerms(state: GameState, houseId: string) {
  const w = warWith(state, houseId);
  if (!w) return null;
  const seasons = state.turn - w.since;
  const score = scoreFor(w, state.playerId);
  const leader = opponentOf(w, state.playerId);
  const tribute = Math.round(Math.max(0, state.factions[leader].credits) * WAR.tributeShare);
  return {
    white: score >= 0 || (score >= WAR.whitePeaceScore && seasons >= WAR.whitePeaceAfter),
    tribute: score >= WAR.tributeScore ? tribute : null,
    yieldCost: WAR.demandTribute,
    /** You lead your side: peace ends the war for everyone. Otherwise you make a separate peace and leave it. */
    whole: [w.attackers[0], w.defenders[0]].includes(state.playerId),
  };
}

/** Ends a war for everyone in it: truces between the two sides, a little goodwill, armies home. */
export function endWar(state: GameState, war: War, how: string, news?: string[]) {
  state.wars = state.wars.filter((w) => w.id !== war.id);
  for (const a of war.attackers) {
    for (const d of war.defenders) {
      state.truces[pairKey(a, d)] = state.turn + WAR.truceSeasons;
      shiftOpinion(state, a, d, WAR.peaceOpinion);
      shiftOpinion(state, d, a, WAR.peaceOpinion);
    }
  }
  for (const fid of [...war.attackers, ...war.defenders]) homeIfNoFoe(state, fid);
  const line = `Peace between ${Name(state, war.attackers[0])} and ${nameOf(state, war.defenders[0])}: ${how}.`;
  chronicle(state, line);
  news?.push(line);
}

/** One faction leaves a war it doesn't lead, with a truce toward the other side. */
function withdraw(state: GameState, war: War, fid: string, how: string) {
  const foes = foesIn(war, fid);
  war.attackers = war.attackers.filter((x) => x !== fid);
  war.defenders = war.defenders.filter((x) => x !== fid);
  for (const foe of foes) {
    state.truces[pairKey(fid, foe)] = state.turn + WAR.truceSeasons;
    shiftOpinion(state, foe, fid, WAR.peaceOpinion);
  }
  homeIfNoFoe(state, fid);
  chronicle(state, `${Name(state, fid)} made a separate peace with ${state.factions[foes[0]].name}: ${how}.`);
}

/** An army whose target is no longer an enemy's comes home. */
function homeIfNoFoe(state: GameState, fid: string) {
  const a = state.factions[fid]?.army;
  if (!a || a.target === null) return;
  const owner = state.tiles[a.target].owner;
  if (!owner || !enemies(state, fid).has(owner)) {
    a.target = null;
    a.siege = 0;
  }
}

/** Ends your war with a faction (from a peace card or the Factions tab). Positive credits are tribute to you. */
export function endWarWith(state: GameState, houseId: string, credits: number) {
  const w = warWith(state, houseId);
  if (!w) return;
  const leader = opponentOf(w, state.playerId);
  const r = state.factions[leader];
  if (credits > 0) player(state).credits += Math.min(credits, Math.max(0, r.credits));
  r.credits = Math.max(0, r.credits - credits);
  const how = credits > 0 ? `${r.name} paid ${credits} credits` : credits < 0 ? `you paid ${-credits} credits` : 'neither side gained';
  if ([w.attackers[0], w.defenders[0]].includes(state.playerId)) endWar(state, w, how);
  else withdraw(state, w, state.playerId, how);
}

export function makePeace(state: GameState, houseId: string, terms: 'white' | 'tribute' | 'yield'): ActionResult {
  const t = peaceTerms(state, houseId);
  if (!t) return fail('Not at war with them');
  if (terms === 'white' && !t.white) return fail('They think they can still win');
  if (terms === 'tribute' && t.tribute === null) return fail(`They won't pay until the war goes better for you`);
  if (terms === 'yield' && player(state).credits < t.yieldCost) return fail(`Costs ${t.yieldCost} credits, you have ${player(state).credits}`);
  const next = clone(state);
  if (terms === 'yield') player(next).credits -= t.yieldCost;
  endWarWith(next, houseId, terms === 'tribute' ? t.tribute! : terms === 'yield' ? -t.yieldCost : 0);
  return { ok: true, state: next };
}

// ---------- The season ----------

const lossShare = ([lo, hi]: [number, number], rand: () => number) => lo + rand() * (hi - lo);
const luck = (rand: () => number) => 1 + WAR.luck * (rand() * 2 - 1);

function loseArmy(state: GameState, fid: string, share: number) {
  const a = state.factions[fid].army;
  a.troops -= Math.round(a.troops * share);
  a.drones -= Math.round(a.drones * share);
}

function commanderRisk(state: GameState, fid: string, lost: boolean, rand: () => number, news: string[]) {
  const c = commanderOf(state, fid);
  if (!c) return;
  if (rand() < (lost ? WAR.commanderDeathIfLost : WAR.commanderDeath)) {
    c.died = state.turn;
    state.factions[fid].army.commanderId = null;
    if (fid === state.playerId) {
      news.push(`${fullName(state, c)} fell in battle.`);
      handleDeath(state, c, news);
    } else {
      const line = `${fullName(state, c)} of ${state.factions[fid].name} fell in battle.`;
      chronicle(state, line);
      if (c.id === state.factions[fid].headId) news.push(succeed(state, fid, c, rand));
      else news.push(line);
    }
  }
}


/**
 * A holding falls to `fid`: the building and its hex are now its own, and it
 * takes loot. A house that loses its seat moves it; one that loses every
 * building and colonist is gone. Returns nothing; news goes in `news`.
 */
function capture(state: GameState, war: War, fid: string, index: number, news: string[]) {
  const tile = state.tiles[index];
  const loser = tile.owner!;
  const kind = tile.building!;
  tile.owner = fid;
  tile.tier = 'manual';
  tile.road = null;
  tile.stock = {};
  delete tile.paused;
  addScore(war, fid, kind === 'hall' ? WAR.score.hallCapture : WAR.score.capture);
  const r = state.factions[loser];
  const loot = Math.round(Math.max(0, r.credits) * (kind === 'hall' ? WAR.hallLoot : WAR.loot));
  r.credits -= loot;
  state.factions[fid].credits += loot;
  for (const f of Object.values(state.factions)) {
    if (f.army.target === index) {
      f.army.target = null;
      f.army.siege = 0;
    }
  }
  const line = `${Name(state, fid)} took ${nameOf(state, loser)}'s ${BUILDINGS[kind].name.toLowerCase()}${loot ? ` and ${loot} credits of loot` : ''}.`;
  chronicle(state, line);
  news.push(line);
  if (r.capital === index) reseat(state, loser, news);
}

/** A house that lost its seat moves it to another of its buildings; with none left it is gone. */
function reseat(state: GameState, fid: string, news: string[]) {
  const f = state.factions[fid];
  const left = holdings(state, fid);
  const hall = left.find((h) => h.kind === 'hall') ?? left[0];
  if (hall) {
    f.capital = hall.index;
    return;
  }
  if (fid === state.playerId) {
    state.gameOver = { turn: state.turn, reason: 'Your last building fell. The house is broken.' };
    chronicle(state, 'The house was broken in war.');
    return;
  }
  f.gone = true;
  f.population = 0;
  f.army.troops = 0;
  f.army.target = null;
  state.federation = state.federation.filter((x) => x !== fid);
  for (const w of warsOf(state, fid)) {
    if ([w.attackers[0], w.defenders[0]].includes(fid)) endWar(state, w, `${f.name} is no more`, news);
    else {
      w.attackers = w.attackers.filter((x) => x !== fid);
      w.defenders = w.defenders.filter((x) => x !== fid);
    }
  }
  const line = `${f.name} lost its last holding and is no more.`;
  chronicle(state, line);
  news.push(line);
}

function siegeBattle(state: GameState, war: War, fid: string, rand: () => number, news: string[]) {
  const a = state.factions[fid].army;
  const index = a.target!;
  const owner = state.tiles[index].owner!;
  const kind = state.tiles[index].building!;
  const loudly = fid === state.playerId || owner === state.playerId;
  const won = fieldStrength(state, fid) * luck(rand) > defenceAt(state, index) * luck(rand);
  const def = state.factions[owner].army;
  const need = kind === 'hall' ? WAR.hallSiegeWins : WAR.siegeWins;
  const what = `${nameOf(state, owner)}'s ${BUILDINGS[kind].name.toLowerCase()}`;
  if (won) {
    loseArmy(state, fid, def.troops + def.drones ? lossShare(WAR.winnerLoss, rand) : 0);
    if (def.target === null) loseArmy(state, owner, lossShare(WAR.loserLoss, rand));
    a.siege += 1;
    addScore(war, fid, WAR.score.battleWon);
    if (loudly) news.push(`Siege of ${what} by ${nameOf(state, fid)}: a victory for the attackers (${Math.min(a.siege, need)} of ${need}).`);
    if (a.siege >= need) capture(state, war, fid, index, news);
  } else {
    loseArmy(state, fid, lossShare(WAR.loserLoss, rand));
    if (def.target === null) loseArmy(state, owner, lossShare(WAR.winnerLoss, rand));
    addScore(war, fid, WAR.score.battleLost);
    if (loudly) news.push(`Siege of ${what} by ${nameOf(state, fid)}: the attackers were thrown back.`);
  }
  commanderRisk(state, fid, !won, rand, news);
}

/** An army at home strikes one of an enemy's buildings near it and burns it, unless the guard drives it off. */
function raid(state: GameState, war: War, fid: string, victim: string, rand: () => number, news: string[]) {
  const f = state.factions[fid];
  const coord = (i: number) => toCoord(i, state.width);
  const from = f.capital >= 0 && state.tiles[f.capital].owner === fid ? f.capital : (holdings(state, fid)[0]?.index ?? state.factions[victim].capital);
  const targets = state.tiles
    .flatMap((t, i) => (t.building && t.owner === victim && t.building !== 'hall' ? [i] : []))
    .sort((a, b) => distance(coord(a), coord(from)) - distance(coord(b), coord(from)))
    .slice(0, 3);
  if (!targets.length) return;
  const target = targets[Math.floor(rand() * targets.length)];
  const name = BUILDINGS[state.tiles[target].building!].name.toLowerCase();
  const home = homeStrength(state, victim);
  const guardHome = state.factions[victim].army.target === null;
  const repelled = home * WAR.defence * luck(rand) >= fieldStrength(state, fid) * luck(rand);
  const loudly = fid === state.playerId || victim === state.playerId;
  if (repelled) {
    loseArmy(state, fid, lossShare(WAR.loserLoss, rand));
    if (home > 0) loseArmy(state, victim, lossShare(WAR.winnerLoss, rand) * (guardHome ? 1 : 0.5));
    addScore(war, fid, -WAR.score.raidRepelled);
    if (loudly) news.push(`${Name(state, fid)} raided ${nameOf(state, victim)}'s ${name}; the guards drove them off.`);
  } else {
    loseArmy(state, fid, lossShare(WAR.winnerLoss, rand));
    if (home > 0) loseArmy(state, victim, lossShare(WAR.loserLoss, rand) * (guardHome ? 1 : 0.5));
    const tile = state.tiles[target];
    tile.building = null;
    tile.tier = 'manual';
    tile.stock = {};
    delete tile.paused;
    releaseIfEmpty(state, target);
    addScore(war, fid, -WAR.score.raidLost);
    state.factions[victim].mood = Math.max(0, state.factions[victim].mood - 5);
    const line = `${Name(state, fid)} raided and burned ${nameOf(state, victim)}'s ${name}.`;
    if (loudly) chronicle(state, line);
    if (loudly) news.push(line);
  }
  if (guardHome && home > 0) commanderRisk(state, victim, !repelled, rand, news);
}

function warCard(state: GameState, title: string, text: string, foe: string, choices: PendingEvent['choices']): PendingEvent {
  const card: PendingEvent = { id: state.nextEventId++, defId: 'war', title, text, subjectId: state.factions[foe].headId, choices };
  state.events.push(card);
  return card;
}

/** Your troops' pay. Unpaid troops go home; unpaid drones are left to rust. */
function payArmy(state: GameState, news: string[]) {
  const a = player(state).army;
  const upkeep = a.troops * WAR.troopUpkeep + a.drones * WAR.droneUpkeep;
  if (!upkeep) return;
  if (player(state).credits >= upkeep) {
    player(state).credits -= upkeep;
    return;
  }
  const deserters = Math.ceil((upkeep - player(state).credits) / WAR.troopUpkeep);
  const left = Math.min(a.troops, deserters);
  a.troops -= left;
  player(state).population += left;
  if (left < deserters) a.drones = Math.max(0, a.drones - (deserters - left));
  player(state).credits = 0;
  news.push(`Unpaid, ${left} troops went home.`);
}

/** Your side of a war: the other side's leader offers or demands terms on a card. */
function playerTerms(state: GameState, war: War) {
  const foe = opponentOf(war, state.playerId);
  const r = state.factions[foe];
  const score = scoreFor(war, state.playerId);
  const pending = state.events.some((e) => e.defId === 'war' && e.subjectId === r.headId);
  if (pending) return;
  if (score >= WAR.offerScore) {
    const tribute = Math.round(Math.max(0, r.credits) * WAR.tributeShare);
    warCard(state, `${r.name} sues for peace`, `Beaten, ${r.name} offers ${tribute} credits to end the war.`, foe, [
      { label: 'Accept', effects: [{ kind: 'peace', houseId: foe, credits: tribute }] },
      { label: 'Fight on', effects: [{ kind: 'note', text: 'The war goes on' }] },
    ]);
  } else if (score <= WAR.demandScore) {
    warCard(state, `${r.name} demands tribute`, `Winning, ${r.name} will end the war for ${WAR.demandTribute} credits.`, foe, [
      { label: 'Pay', effects: [{ kind: 'credits', amount: -WAR.demandTribute }, { kind: 'peace', houseId: foe, credits: -WAR.demandTribute }] },
      { label: 'Refuse', effects: [{ kind: 'note', text: 'The war goes on' }] },
    ]);
  }
}

/** Wars run by the computer on both sides settle themselves: tribute when one side wins, white peace when it drags on. */
function settle(state: GameState, war: War, news: string[]) {
  const [a] = war.attackers;
  const [d] = war.defenders;
  const seasons = state.turn - war.since;
  const pay = (from: string, to: string) => {
    const n = Math.round(Math.max(0, state.factions[from].credits) * WAR.tributeShare);
    state.factions[from].credits -= n;
    state.factions[to].credits += n;
    return n;
  };
  if (war.score >= WAR.offerScore) endWar(state, war, `${Name(state, d)} paid ${pay(d, a)} credits`, news);
  else if (war.score <= WAR.demandScore) endWar(state, war, `${Name(state, a)} paid ${pay(a, d)} credits`, news);
  else if (seasons >= WAR.ai.peaceAfter && Math.abs(war.score) < WAR.tributeScore) endWar(state, war, 'neither side gained', news);
}

/**
 * One season of war: your troops' pay, every army's siege battle and raids,
 * terms offered or settled, and the computer's houses choosing their wars.
 * Returns news lines.
 */
export function warSeason(state: GameState, rand: () => number): string[] {
  const news: string[] = [];
  if (player(state).kind === 'house') payArmy(state, news);
  if (player(state).army.troops + player(state).army.drones === 0) player(state).army.target = null;

  for (const fid of Object.keys(state.factions)) {
    const f = state.factions[fid];
    if (f.ai && f.kind === 'house' && !f.gone) aiWar(state, fid, rand, news);
  }

  for (const war of [...state.wars]) {
    for (const fid of [...war.attackers, ...war.defenders]) {
      if (!state.wars.includes(war)) break;
      const f = state.factions[fid];
      if (f.gone) continue;
      const t = f.army.target;
      if (t !== null && state.tiles[t].building && foesIn(war, fid).includes(state.tiles[t].owner ?? '')) siegeBattle(state, war, fid, rand, news);
      if (state.gameOver) return news;
    }
    if (!state.wars.includes(war)) continue;
    // Armies left at home may raid.
    for (const fid of [...war.attackers, ...war.defenders]) {
      const f = state.factions[fid];
      if (!f.ai || f.gone || f.army.target !== null || f.army.troops < WAR.raidMinTroops) continue;
      const [lo, hi] = WAR.raidChance;
      if (rand() >= lo + (hi - lo) * aggression(state, fid)) continue;
      const foes = foesIn(war, fid).filter((x) => !state.factions[x].gone);
      if (foes.length) raid(state, war, fid, foes[Math.floor(rand() * foes.length)], rand, news);
      if (state.gameOver) return news;
    }
    if (!state.wars.includes(war)) continue;
    if (involvesYou(state, war) && !player(state).ai) playerTerms(state, war);
    else settle(state, war, news);
  }
  if (warsOf(state, state.playerId).length) player(state).mood = Math.max(0, player(state).mood + WAR.warMood);
  return news;
}

// ---------- The computer's wars ----------

/** Owners of the land within `reach` hexes of a faction's own. */
function neighbours(state: GameState, fid: string, reach: number): Set<string> {
  const dist = new Map<number, number>();
  const queue: number[] = [];
  state.tiles.forEach((t, i) => {
    if (t.owner === fid) {
      dist.set(i, 0);
      queue.push(i);
    }
  });
  const out = new Set<string>();
  for (let q = 0; q < queue.length; q++) {
    const i = queue[q];
    const d = dist.get(i)!;
    const o = state.tiles[i].owner;
    if (o && o !== fid) out.add(o);
    if (d >= reach) continue;
    for (const n of neighbors(i, state.width, state.height)) {
      if (dist.has(n)) continue;
      dist.set(n, d + 1);
      queue.push(n);
    }
  }
  return out;
}

/** Why a house wants war with another, as a list; empty for none. */
export function reasonsForWar(state: GameState, fid: string, target: string): string[] {
  const out: string[] = [];
  if (state.tiles.some((t, i) => t.owner === target && rareGood(state, i) !== null && knows(state, i, fid))) out.push('a rare find on their land');
  if (opinion(state, fid, target) <= WAR.ai.hatred) out.push('hatred');
  if (target === state.playerId && state.grievances.includes(fid)) out.push('a claim on you');
  if (place(state, fid, 'habitat', { budget: Infinity, probe: true }) === null) out.push('no room to grow');
  return out;
}

/** The enemy holding a house's army should march on, or null to stay home. */
function pickTarget(state: GameState, fid: string): number | null {
  const f = state.factions[fid];
  const foes = enemies(state, fid);
  if (!foes.size) return null;
  const coord = (i: number) => toCoord(i, state.width);
  const home = coord(f.capital >= 0 ? f.capital : 0);
  const strength = fieldStrength(state, fid);
  if (strength <= 0) return null;
  let best: number | null = null;
  let bestScore = -Infinity;
  state.tiles.forEach((t, i) => {
    if (!t.owner || !t.building || !foes.has(t.owner)) return;
    if (strength < defenceAt(state, i) * WAR.ai.marchAt) return;
    // The nearest, and above all a rare find it covets.
    const score = -distance(coord(i), home) + (rareGood(state, i) !== null ? 6 : 0) + (t.building === 'hall' ? -2 : 0);
    if (score > bestScore) {
      bestScore = score;
      best = i;
    }
  });
  return best;
}

/** The best warrior of a house's family takes its army. */
function pickCommander(state: GameState, fid: string) {
  const a = state.factions[fid].army;
  if (commanderOf(state, fid)) return;
  const best = commanders(state, fid)
    .filter((c) => ageOf(c, state.turn) <= 65)
    .sort((x, y) => effectiveSkills(y).war - effectiveSkills(x).war || x.id - y.id)[0];
  a.commanderId = best?.id ?? null;
}

/** A computer house's war for the season: targets and commander if at war; otherwise whether to start one, or come back to the federation. */
function aiWar(state: GameState, fid: string, rand: () => number, news: string[]) {
  const f = state.factions[fid];
  if (warsOf(state, fid).length) {
    pickCommander(state, fid);
    const target = pickTarget(state, fid);
    if (target !== f.army.target) {
      f.army.target = target;
      f.army.siege = 0;
    }
    return;
  }
  f.army.target = null;
  // Out of the federation and at peace: ask to come back, unless its head wants war.
  if (!isMember(state, fid) && !rejoinBlocked(state, fid) && aggression(state, fid) < 0.5) {
    const { yes, no } = welcome(state, fid);
    if (yes.length >= no.length) news.push(rejoin(state, fid));
    return;
  }
  if (f.army.troops < WAR.ai.minTroops) return;
  const temper = aggression(state, fid);
  // Neighbours it might covet or crowd, and anyone it hates or holds a claim on.
  const candidates = neighbours(state, fid, WAR.ai.reach);
  for (const id of Object.keys(state.factions)) if (opinion(state, fid, id) <= WAR.ai.hatred) candidates.add(id);
  if (state.grievances.includes(fid)) candidates.add(state.playerId);
  for (const target of candidates) {
    if (target === fid) continue;
    if (!warrable(state, target) || inTruce(state, fid, target) || pledged(state, fid, target)) continue;
    const reasons = reasonsForWar(state, fid, target);
    if (!reasons.length) continue;
    // Its allies' armies count against it; a marriage between the houses stays its hand.
    if (fieldStrength(state, fid) + aidFor(state, fid) * 0.5 < Math.max(2, homeStrength(state, target) + aidFor(state, target)) * WAR.ai.strength) continue;
    if (rand() >= WAR.ai.declareChance * temper * reasons.length * (kin(state, fid, target) ? DIPLOMACY.kinWar : 1)) continue;
    if (bound(state, fid, target)) news.push(leave(state, fid, `to make war on ${nameOf(state, target)}`));
    startWar(state, fid, target, news, rand);
    if (target === state.playerId && !player(state).ai) {
      const r = state.factions[fid];
      warCard(state, `${r.name} declares war`, `${r.name} marches with ${r.army.troops} troops, for ${reasons.join(' and ')}. Raise troops, build drones, or buy peace.`, fid, [
        { label: 'To arms', effects: [{ kind: 'note', text: 'Manage the war from the Factions tab' }] },
        { label: `Buy peace at once`, effects: [{ kind: 'credits', amount: -WAR.demandTribute }, { kind: 'peace', houseId: fid, credits: -WAR.demandTribute }] },
      ]);
    }
    return;
  }
}

export type PeaceEffect = Extract<Effect, { kind: 'peace' }>;
