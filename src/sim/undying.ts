import { player } from './factions';
import { ROBOTS } from '../data/undying';
import { ageOf, charById, chronicle, findHeir, fullName, livingFamily } from './family';
import type { Character, GameState } from './state';

export const isRobot = (c: Character | undefined) => !!c && c.fate === 'robot' && c.died === null;

/** Living family members in robot bodies. */
export function undying(state: GameState): Character[] {
  return livingFamily(state).filter(isRobot);
}

/** What a robot body costs now. */
export function robotCost(state: GameState): { credits: number; parts: number } {
  const factor = state.laws.robotics === 'licensed' ? 1.5 : 1;
  return { credits: Math.round(ROBOTS.credits * factor), parts: ROBOTS.parts };
}

/** Why no robot body can be made now, or null. */
export function robotBlocked(state: GameState): string | null {
  if (state.laws.robotics === 'banned') return 'The council has banned robotics';
  if (state.laws.undying === 'none') return 'The council has stripped the undying of all rights';
  return null;
}

export const mayLead = (state: GameState) => state.laws.undying === 'full';

export function partsInStore(state: GameState): number {
  return state.tiles.reduce((sum, t) => sum + (t.owner === state.playerId ? (t.stock.parts ?? 0) : 0), 0);
}

/** Takes up to `n` machine parts from any store; returns how many it found. */
export function takeParts(state: GameState, n: number): number {
  let taken = 0;
  for (const t of state.tiles) {
    if (taken >= n) break;
    if (t.owner !== state.playerId) continue;
    const have = t.stock.parts ?? 0;
    const take = Math.min(have, n - taken);
    if (take > 0) {
      t.stock.parts = have - take;
      taken += take;
    }
  }
  return taken;
}

/** Hands the house to the heir. Returns the new head, or null if there is none. */
export function stepDown(state: GameState, c: Character): Character | null {
  const heir = findHeir(state, c.id);
  if (!heir) return null;
  player(state).headId = heir.id;
  chronicle(state, `${fullName(state, c)} handed the house to ${fullName(state, heir)}, ${ageOf(heir, state.turn)}.`);
  return heir;
}

/** After a law change: the undying give up what they may no longer hold. */
export function enforceUndying(state: GameState) {
  const lead = charById(state, player(state).headId);
  if (isRobot(lead) && !mayLead(state)) stepDown(state, lead!);
  if (state.laws.undying === 'none' && isRobot(charById(state, player(state).army.commanderId))) player(state).army.commanderId = null;
}

/**
 * One season for the robot bodies: machine parts are fed to them, and bodies
 * that wear out fail. Returns the robots whose bodies failed (now dead).
 */
export function robotSeason(state: GameState, news: string[]): Character[] {
  const failed: Character[] = [];
  for (const c of undying(state)) {
    const fed = takeParts(state, ROBOTS.partsPerSeason) >= ROBOTS.partsPerSeason;
    c.wear = Math.min(ROBOTS.failAt, (c.wear ?? 0) + (fed ? ROBOTS.wear : ROBOTS.wearUnfed));
    if (!fed) news.push(`There were no machine parts for ${c.name}'s body. It is wearing out (${c.wear}%).`);
    if (c.wear >= ROBOTS.failAt) {
      c.died = state.turn;
      c.fate = null;
      news.push(`The robot body of ${fullName(state, c)} has failed.`);
      failed.push(c);
    }
  }
  return failed;
}
