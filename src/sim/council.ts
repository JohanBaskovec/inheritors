import { isMember, members } from './federation';
import { agendaOf } from './temper';
import { houseDef, houseDefs } from './houses';
import { player } from './factions';
import { lawPreference } from '../data/houses';
import { LAWS, LAW_BY_ID } from '../data/laws';
import { POLITICS } from '../data/politics';
import type { ActionResult } from './actions';
import type { Effect } from './effects';
import { playerSeats, rival, rivalSeats, seats } from './rivals';
import { opinion, inTruce } from './relations';
import { aggression } from './temper';
import { inWar } from './war';
import type { CouncilMotion, CouncilVote, EventChoice, GameState, PendingEvent, War } from './state';

const optionName = (lawId: string, option: string) => LAW_BY_ID[lawId].options.find((o) => o.id === option)!.name;

export function motionTitle(lawId: string, option: string): string {
  return `${LAW_BY_ID[lawId].name}: ${optionName(lawId, option)}`;
}

/** Whether you sit at the council table yourself: a member, playing your own house. */
export function sitting(state: GameState): boolean {
  return isMember(state, state.playerId) && !player(state).ai;
}

/** Members who vote, other than you when you sit (a computer-run you votes as the houses do). */
function voters(state: GameState, but: string[]): string[] {
  return members(state).filter((m) => !but.includes(m) && state.factions[m].kind === 'house' && !(m === state.playerId && sitting(state)));
}

function vote(score: number): Pick<CouncilVote, 'vote' | 'wavering'> {
  return { vote: score > 0 ? 'for' : score < 0 ? 'against' : 'abstain', wavering: Math.abs(score) < POLITICS.waverBelow };
}

/** The members' votes on letting a house back in: those that think well of it say yes. */
export function readmitMotion(state: GameState, fid: string): CouncilMotion {
  const votes = voters(state, [fid]).map((m) => ({ houseId: m, seats: seats(state, m), ...vote(opinion(state, m, fid) + 1) }));
  return { kind: 'readmit', subject: fid, lawId: '', option: '', proposer: fid, votes, playerSeats: sitting(state) ? playerSeats(state) : 0 };
}

/** The members' votes on going to war, as one, for a member an outsider attacked. */
export function warMotion(state: GameState, war: War): CouncilMotion {
  const [attacker] = war.attackers;
  const [victim] = war.defenders;
  const F = POLITICS.federation;
  const votes = voters(state, []).map((m) => {
    if (m === victim) return { houseId: m, seats: seats(state, m), vote: 'for' as const, wavering: false };
    const score = opinion(state, m, victim) - opinion(state, m, attacker) / 2 + aggression(state, m) * F.callAggression + F.callBias - (inTruce(state, m, attacker) ? 30 : 0);
    return { houseId: m, seats: seats(state, m), ...vote(Math.round(score)) };
  });
  return { kind: 'war', subject: victim, warId: war.id, lawId: '', option: '', proposer: victim, votes, playerSeats: sitting(state) && !inWar(war, state.playerId) ? playerSeats(state) : 0 };
}

/** The effects of a decided motion of any kind. */
function outcome(m: CouncilMotion, passes: boolean, forSeats: number, againstSeats: number): Effect[] {
  const count = `${forSeats} seats to ${againstSeats}`;
  if (!passes) return [{ kind: 'note', text: `The motion fails, ${count}` }];
  if (m.kind === 'readmit') return [{ kind: 'readmit', houseId: m.subject! }, { kind: 'note', text: `Passes ${count}` }];
  if (m.kind === 'war') return [{ kind: 'federationWar', warId: m.warId! }, { kind: 'note', text: `Passes ${count}: every member goes to war` }];
  return [{ kind: 'law', lawId: m.lawId, option: m.option }, { kind: 'note', text: `Passes ${count}` }];
}

/** Puts a readmission or war motion to the council: on a card when you sit, decided among the members otherwise. Returns whether it passed (always false while your card waits). */
export function putToCouncil(state: GameState, m: CouncilMotion, news: string[]): boolean {
  const name = (id: string) => state.factions[id]?.name ?? id;
  const what = m.kind === 'readmit' ? `letting ${name(m.subject!)} back into the federation` : `going to war for ${name(m.subject!)}`;
  if (sitting(state) && m.playerSeats > 0) {
    const pick = (label: string, yours: 'for' | 'against' | 'abstain'): EventChoice => {
      const { forSeats, againstSeats, passes } = tally(m, yours, false);
      return { label, effects: outcome(m, passes, forSeats, againstSeats) };
    };
    const text =
      m.kind === 'readmit'
        ? `${name(m.subject!)} left the federation and asks to come back. If the members agree, it sits on the council again and may not fight any member.`
        : `${name(m.subject!)} was attacked by an outsider and asks the federation to go to war as one. If the motion passes, every member joins the war, you included.`;
    state.events.push({
      id: state.nextEventId++,
      defId: 'council',
      title: 'The council meets',
      text,
      subjectId: state.factions[m.subject!]?.headId ?? null,
      choices: [pick('Vote for', 'for'), pick('Vote against', 'against'), pick('Abstain', 'abstain')],
      council: m,
    });
    news.push(`The council meets on ${what}.`);
    return false;
  }
  const { forSeats, againstSeats, passes } = tally(m, 'abstain', false);
  news.push(`The council voted on ${what}: ${passes ? 'passed' : 'failed'}, ${forSeats} seats to ${againstSeats}.`);
  return passes;
}

/** How each rival house will vote, before you have your say. */
export function makeMotion(state: GameState, lawId: string, option: string, proposer: string, rand: () => number): CouncilMotion {
  const current = state.laws[lawId];
  const votes = houseDefs(state).filter((h) => rival(state, h.id) && isMember(state, h.id)).map((h) => {
    let score = (lawPreference(agendaOf(state, h.id), lawId, option) - lawPreference(agendaOf(state, h.id), lawId, current)) * 10 + Math.round(rand() * 8 - 4);
    // Friends of the one proposing lean its way, rivals against.
    score += Math.round(opinion(state, h.id, proposer === 'player' ? state.playerId : proposer) / 5);
    if (proposer === h.id) score = 100;
    return {
      houseId: h.id,
      seats: rivalSeats(state, h.id),
      vote: score > 0 ? ('for' as const) : score < 0 ? ('against' as const) : ('abstain' as const),
      wavering: Math.abs(score) < POLITICS.waverBelow,
    };
  });
  return { lawId, option, proposer, votes, playerSeats: playerSeats(state) };
}

/** Seats for and against, with your vote and any lobbying. */
export function tally(m: CouncilMotion, yours: 'for' | 'against' | 'abstain', lobby: boolean) {
  let forSeats = yours === 'for' ? m.playerSeats : 0;
  let againstSeats = yours === 'against' ? m.playerSeats : 0;
  for (const v of m.votes) {
    const vote = lobby && v.wavering && v.houseId !== m.proposer && yours !== 'abstain' ? yours : v.vote;
    if (vote === 'for') forSeats += v.seats;
    if (vote === 'against') againstSeats += v.seats;
  }
  return { forSeats, againstSeats, passes: forSeats > againstSeats };
}

function choice(state: GameState, m: CouncilMotion, label: string, yours: 'for' | 'against' | 'abstain', lobby: boolean): EventChoice {
  const { forSeats, againstSeats, passes } = tally(m, yours, lobby);
  const effects: Effect[] = [];
  if (lobby) effects.push({ kind: 'influence', amount: -POLITICS.lobbyCost });
  effects.push(...outcome(m, passes, forSeats, againstSeats));
  if (yours !== 'abstain') {
    const current = state.laws[m.lawId];
    for (const h of houseDefs(state)) {
      if (!rival(state, h.id)) continue;
      if (h.id === m.proposer) {
        effects.push({ kind: 'opinion', houseId: h.id, amount: yours === 'for' ? POLITICS.opinionProposer : -POLITICS.opinionProposer });
        continue;
      }
      const care = lawPreference(agendaOf(state, h.id), m.lawId, m.option) - lawPreference(agendaOf(state, h.id), m.lawId, current);
      if (Math.abs(care) >= 2) {
        const withThem = (care > 0) === (yours === 'for');
        effects.push({ kind: 'opinion', houseId: h.id, amount: withThem ? POLITICS.opinionCares : -POLITICS.opinionCares });
      }
    }
  }
  return { label, effects };
}

function motionCard(state: GameState, m: CouncilMotion): PendingEvent {
  const law = LAW_BY_ID[m.lawId];
  const option = law.options.find((o) => o.id === m.option)!;
  const now = optionName(m.lawId, state.laws[m.lawId]);
  const who = m.proposer === 'player' ? 'You propose' : `${houseDef(state, m.proposer).name} proposes`;
  const wavering = m.votes.some((v) => v.wavering && v.houseId !== m.proposer);
  const choices: EventChoice[] =
    m.proposer === 'player'
      ? [
          choice(state, m, 'Call the vote', 'for', false),
          ...(wavering ? [choice(state, m, 'Lobby the waverers, then vote', 'for', true)] : []),
          { label: 'Withdraw the motion', effects: [{ kind: 'note', text: 'Nothing changes' }] },
        ]
      : [
          choice(state, m, 'Vote for', 'for', false),
          ...(wavering ? [choice(state, m, 'Lobby the waverers, vote for', 'for', true)] : []),
          choice(state, m, 'Vote against', 'against', false),
          ...(wavering ? [choice(state, m, 'Lobby the waverers, vote against', 'against', true)] : []),
          choice(state, m, 'Abstain', 'abstain', false),
        ];
  return {
    id: state.nextEventId++,
    defId: 'council',
    title: 'The council meets',
    text: `${who} to change ${law.name.toLowerCase()} from ${now} to ${option.name}. ${option.effect}`,
    subjectId: null,
    choices,
    council: m,
  };
}

/** The change a house would most like to make, if any. */
function wish(state: GameState, houseId: string): { lawId: string; option: string } | null {
  const h = agendaOf(state, houseId);
  let best: { lawId: string; option: string; gain: number } | null = null;
  for (const law of LAWS) {
    // The undying trouble the council only once someone has a robot body.
    if (law.id === 'undying' && !state.characters.some((c) => c.household === state.playerId && c.fate === 'robot' && c.died === null)) continue;
    const current = lawPreference(h, law.id, state.laws[law.id]);
    for (const o of law.options) {
      const gain = lawPreference(h, law.id, o.id) - current;
      if (gain > 0 && (!best || gain > best.gain)) best = { lawId: law.id, option: o.id, gain };
    }
  }
  return best;
}

/** Every spring from year 2 the council votes on one motion: yours, or a house's. */
export function councilSession(state: GameState, rand: () => number, news: string[]) {
  if (state.turn < POLITICS.sessionEvery || state.turn % POLITICS.sessionEvery !== 0) return;
  let motion: CouncilMotion | null = null;
  const seated = sitting(state);
  if (!isMember(state, state.playerId)) state.proposal = null;
  if (state.proposal) {
    motion = makeMotion(state, state.proposal.lawId, state.proposal.option, 'player', rand);
    state.proposal = null;
  } else {
    // The house with the most influence to spend puts what its head believes in to the vote.
    const houses = houseDefs(state)
      .filter((h) => rival(state, h.id) && isMember(state, h.id) && state.factions[h.id].influence >= POLITICS.aiProposeAbove)
      .sort((a, b) => state.factions[b.id].influence - state.factions[a.id].influence || a.id.localeCompare(b.id));
    for (const h of houses) {
      const w = wish(state, h.id);
      if (!w) continue;
      motion = makeMotion(state, w.lawId, w.option, h.id, rand);
      state.factions[h.id].influence -= POLITICS.proposeCost;
      break;
    }
  }
  if (!motion) {
    news.push('The council met; no one proposed a change.');
    return;
  }
  if (!seated) {
    // Without you at the table, the members vote among themselves.
    const { forSeats, againstSeats, passes } = tally(motion, 'abstain', false);
    if (passes) state.laws[motion.lawId] = motion.option;
    news.push(`The council voted on ${motionTitle(motion.lawId, motion.option)}: ${passes ? 'passed' : 'failed'}, ${forSeats} seats to ${againstSeats}.`);
    return;
  }
  state.events.push(motionCard(state, motion));
  news.push(`The council meets on ${motionTitle(motion.lawId, motion.option)}.`);
}

/** Why you can't put this change to the council now, or null. */
export function canPropose(state: GameState, lawId: string, option: string): string | null {
  if (!LAW_BY_ID[lawId]?.options.some((o) => o.id === option)) return 'No such law';
  if (state.laws[lawId] === option) return 'Already the law';
  if (!isMember(state, state.playerId)) return 'Only members of the federation sit on its council';
  if (state.proposal) return 'You already have a motion before the council';
  if (player(state).influence < POLITICS.proposeCost) return `Needs ${POLITICS.proposeCost} influence, you have ${player(state).influence}`;
  return null;
}

export function propose(state: GameState, lawId: string, option: string): ActionResult {
  const error = canPropose(state, lawId, option);
  if (error) return { ok: false, error };
  const next = structuredClone(state);
  player(next).influence -= POLITICS.proposeCost;
  next.proposal = { lawId, option };
  return { ok: true, state: next };
}

/** Turn of the next council session. */
export function nextSession(turn: number): number {
  const every = POLITICS.sessionEvery;
  return Math.max(every, Math.floor(turn / every) * every + every);
}
