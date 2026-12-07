import { readmitMotion, tally } from './council';
import { POLITICS } from '../data/politics';
import type { ActionResult } from './actions';
import { chronicle } from './family';
import { opinion, shiftOpinion } from './relations';
import type { GameState } from './state';

/**
 * The federation: the founding houses' democratic alliance. Its members sit
 * on the council, share its taxes and laws, and never fight each other. A
 * house that wants war with a member leaves first; one that has left may ask
 * to come back once it has been at peace with every member for a while.
 */

const F = POLITICS.federation;

export function isMember(state: GameState, fid: string): boolean {
  return state.federation.includes(fid);
}

/** The members still in the game. */
export function members(state: GameState): string[] {
  return state.federation.filter((id) => state.factions[id] && !state.factions[id].gone);
}

/** Whether the federation forbids a war between two factions: both members. */
export function bound(state: GameState, a: string, b: string): boolean {
  return isMember(state, a) && isMember(state, b);
}

/** A house leaves the federation: no more seats, votes or taxes, and every member thinks less of it. Returns the news line. */
export function leave(state: GameState, fid: string, why?: string): string {
  state.federation = state.federation.filter((id) => id !== fid);
  state.factions[fid].leftTurn = state.turn;
  for (const m of members(state)) shiftOpinion(state, m, fid, F.leaveOpinion);
  const name = fid === state.playerId ? 'Your house' : state.factions[fid].name;
  const line = `${name} left the federation${why ? `, ${why}` : ''}.`;
  chronicle(state, line);
  return line;
}

export function canLeave(state: GameState): string | null {
  if (!isMember(state, state.playerId)) return 'Your house is not in the federation';
  if (state.events.some((e) => e.defId === 'council')) return 'Not while the council is sitting';
  return null;
}

/** You leave the federation, free to fight its members, and without a seat on its council. */
export function leaveFederation(state: GameState): ActionResult {
  const error = canLeave(state);
  if (error) return { ok: false, error };
  const next = structuredClone(state);
  leave(next, next.playerId);
  return { ok: true, state: next };
}

/** Why a house can't ask to come back yet, or null. */
export function rejoinBlocked(state: GameState, fid: string): string | null {
  const f = state.factions[fid];
  if (!f || f.kind !== 'house' || f.gone) return 'Not a house';
  if (isMember(state, fid)) return 'Already a member';
  const at = state.wars.some((w) => [...w.attackers, ...w.defenders].includes(fid) && [...w.attackers, ...w.defenders].some((x) => x !== fid && isMember(state, x)));
  if (at) return 'At war with a member';
  const since = state.turn - (f.leftTurn ?? -99);
  if (since < F.rejoinAfter) return `Left ${since} season${since === 1 ? '' : 's'} ago; the members want ${F.rejoinAfter} seasons of peace first`;
  return null;
}

/** Members who would let a house back in: those that think well enough of it. */
export function welcome(state: GameState, fid: string): { yes: string[]; no: string[] } {
  const yes: string[] = [];
  const no: string[] = [];
  for (const m of members(state)) (opinion(state, m, fid) >= 0 ? yes : no).push(m);
  return { yes, no };
}

/** A house comes back into the federation. Returns the news line. */
export function rejoin(state: GameState, fid: string): string {
  if (!state.federation.includes(fid)) state.federation.push(fid);
  delete state.factions[fid].leftTurn;
  const name = fid === state.playerId ? 'Your house' : state.factions[fid].name;
  const line = `${name} was welcomed back into the federation.`;
  chronicle(state, line);
  return line;
}

/** You ask to come back: the council votes, seat by seat. Turned away, you must wait another spell of peace. */
export function askToRejoin(state: GameState): ActionResult {
  const why = rejoinBlocked(state, state.playerId);
  if (why) return { ok: false, error: why };
  const next = structuredClone(state);
  const m = readmitMotion(next, next.playerId);
  const { forSeats, againstSeats, passes } = tally(m, 'abstain', false);
  if (passes) rejoin(next, next.playerId);
  else {
    next.factions[next.playerId].leftTurn = next.turn;
    chronicle(next, `The council turned your house away, ${againstSeats} seats to ${forSeats}.`);
  }
  return { ok: true, state: next };
}
