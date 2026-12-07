import { spySchemeBonus } from './court';
import { cunning } from './temper';
import { houseDef, houseDefs } from './houses';
import { rival } from './rivals';
import { player } from './factions';

import { SCHEME_BY_ID, SCHEME_RULES as R, type SchemeDef } from '../data/schemes';
import type { ActionResult } from './actions';
import type { Effect } from './effects';
import { houseEffects } from './family';
import { rivalHead } from './rivals';
import { stateRand } from './rng';
import type { EventChoice, GameState } from './state';

const clamp = (n: number) => Math.max(R.minChance, Math.min(R.maxChance, Math.round(n)));
const roll = (rand: () => number) => Math.round(rand() * 1000) / 1000;

/** Percent chances of success and of being found out (if it succeeds, and if it fails). */
export function schemeOdds(state: GameState, schemeId: string, houseId: string) {
  const s = SCHEME_BY_ID[schemeId];
  const skill = houseEffects(state).skills[s.skill];
  if (s.success >= 100) return { success: 100, discovery: 0, discoveryOnFailure: 0 };
  const target = rivalHead(state, houseId);
  let success = s.success + skill * R.successPerSkill - cunning(state, houseId) * R.cunningTarget + spySchemeBonus(state, state.playerId, houseId);
  if (target?.traits.includes('paranoid')) success -= R.paranoidTarget;
  const discovery = s.discovery - skill * R.discoveryPerSkill;
  return { success: clamp(success), discovery: clamp(discovery), discoveryOnFailure: clamp(discovery + R.discoveryOnFailure) };
}

export function canScheme(state: GameState, schemeId: string, houseId: string): string | null {
  const s = SCHEME_BY_ID[schemeId];
  if (!s || !rival(state, houseId)) return 'No such scheme';
  if (state.schemeTurn[houseId] === state.turn) return 'Already plotting against them this season';
  if (state.events.some((e) => e.defId === 'scheme')) return 'Another plan is waiting for your word';
  if (player(state).credits < s.credits) return `Costs ${s.credits} credits, you have ${player(state).credits}`;
  if (player(state).influence < s.influence) return `Needs ${s.influence} influence, you have ${player(state).influence}`;
  return null;
}

function outcome(s: SchemeDef, houseId: string): Effect[] {
  switch (s.id) {
    case 'gifts':
      return [{ kind: 'opinion', houseId, amount: R.giftOpinion }];
    case 'rumours':
      return [{ kind: 'rival', houseId, scandal: R.rumourSeasons }];
    case 'sabotage':
      return [{ kind: 'rival', houseId, wealth: -R.sabotageWealth, troopsShare: R.sabotageTroops }];
    default:
      return [{ kind: 'rival', houseId, killHead: true }];
  }
}

function exposure(state: GameState, s: SchemeDef, houseId: string): Effect[] {
  const out: Effect[] = [{ kind: 'opinion', houseId, amount: -s.exposedOpinion }];
  if (s.exposedOthers) for (const h of houseDefs(state)) if (h.id !== houseId) out.push({ kind: 'opinion', houseId: h.id, amount: -s.exposedOthers });
  if (s.exposedClaim) out.push({ kind: 'claim', houseId, on: 'you' });
  out.push({ kind: 'chronicle', text: `A plot by your house against ${houseDef(state, houseId).name} came to light.` });
  return out;
}

/**
 * Plans a scheme: a card with the cost, the odds and what happens if you are
 * found out. The dice are rolled now, so calling it off and trying again
 * the same season isn't possible.
 */
export function planScheme(state: GameState, schemeId: string, houseId: string): ActionResult {
  const error = canScheme(state, schemeId, houseId);
  if (error) return { ok: false, error };
  const next = structuredClone(state);
  const rand = stateRand(next);
  const s = SCHEME_BY_ID[schemeId];
  const house = houseDef(state, houseId);
  const odds = schemeOdds(next, schemeId, houseId);
  next.schemeTurn[houseId] = next.turn;
  const cost: Effect[] = [];
  if (s.credits) cost.push({ kind: 'credits', amount: -s.credits });
  if (s.influence) cost.push({ kind: 'influence', amount: -s.influence });
  const works = roll(rand);
  const caught = roll(rand);
  // The exposure roll sits inside each branch, so the odds shown don't give the outcome away.
  const exposed = (percent: number): Effect => ({
    kind: 'chance',
    percent,
    roll: caught,
    success: exposure(state, s, houseId),
    failure: [],
    successText: 'found out',
    failureText: 'unseen',
  });
  const go: Effect[] =
    odds.success >= 100
      ? [...cost, ...outcome(s, houseId)]
      : [
          ...cost,
          {
            kind: 'chance',
            percent: odds.success,
            roll: works,
            success: [...outcome(s, houseId), exposed(odds.discovery)],
            failure: [exposed(odds.discoveryOnFailure)],
            successText: 'it works',
            failureText: 'it fails',
          },
          {
            kind: 'note',
            text: `Found out: ${odds.discovery}% if it works, ${odds.discoveryOnFailure}% if not (${house.name} opinion −${s.exposedOpinion}${s.exposedOthers ? `, others −${s.exposedOthers}` : ''}${s.exposedClaim ? ', and they gain a claim on you' : ''})`,
          },
        ];
  const choices: EventChoice[] = [
    { label: odds.success >= 100 ? 'Send them' : 'Go ahead', effects: go },
    { label: 'Call it off', effects: [{ kind: 'note', text: 'Nothing happens' }] },
  ];
  next.events.unshift({
    id: next.nextEventId++,
    defId: 'scheme',
    title: s.name,
    text: `${s.description} Target: ${house.name}.`,
    subjectId: rival(next, houseId)!.headId,
    choices,
  });
  return { ok: true, state: next };
}
