import { player, rivalIds } from './factions';
import { ENDINGS, MYSTERY } from '../data/mystery';
import { SPORES } from '../data/weave';
import { changeOpinion } from './contracts';
import { chronicle, livingFamily } from './family';
import { distance, toCoord } from './hex';
import { queueEvent } from './events';
import type { GameState, MysteryState } from './state';

export function newMystery(): MysteryState {
  return { chapter: 0, since: 0, path: null, heart: null, ending: null, endingTurn: null };
}

/** After the last fire, the Weave is dead. */
export const weaveDead = (state: GameState) => state.mystery?.ending === 'last_fire';

/** The forest hex farthest from the landing site: where the Weave's heart lies. */
function findHeart(state: GameState): number | null {
  const land = toCoord(player(state).capital, state.width);
  let best: number | null = null;
  let far = -1;
  state.tiles.forEach((t, i) => {
    if (t.terrain !== 'forest' || t.building) return;
    const d = distance(land, toCoord(i, state.width));
    if (d > far) [best, far] = [i, d];
  });
  return best;
}

export function pathFor(memory: number): MysteryState['path'] {
  if (memory >= MYSTERY.reckoningAt) return 'reckoning';
  if (memory >= MYSTERY.atonementAt) return 'atonement';
  return 'partnership';
}

function begin(state: GameState, chapter: number, defId: string, rand: () => number, news: string[]) {
  news.push('Something stirs in the Weave.');
  state.mystery.chapter = chapter;
  state.mystery.since = state.turn;
  queueEvent(state, defId, {}, rand);
}

/**
 * One season of the mystery: the next chapter begins when its time has come,
 * a reckoning hardens the Weave, and after the last fire the forest withers.
 * Returns news lines.
 */
export function mysterySeason(state: GameState, rand: () => number): string[] {
  const news: string[] = [];
  const m = state.mystery;
  const open = state.events.some((e) => e.defId.startsWith('mystery_'));
  if (m.ending) {
    if (weaveDead(state)) {
      let withered = 0;
      for (let i = 0; i < state.tiles.length && withered < MYSTERY.witherPerSeason; i++) {
        if (state.tiles[i].terrain === 'forest' && !state.tiles[i].building && !state.clans.some((c) => !c.gone && c.village === i)) {
          state.tiles[i].terrain = 'plains';
          withered++;
        }
      }
      if (withered) news.push('More of the dead forest crumbled to grey plains.');
    }
    return news;
  }
  if (m.path === 'reckoning') state.weave.attitude = Math.max(-100, state.weave.attitude - MYSTERY.reckoningHarm);
  if (open) return news;
  const since = state.turn - m.since;
  const touchedFamily = livingFamily(state).some((c) => c.traits.includes('touched'));
  if (m.chapter === 0) {
    if (state.spores.colony >= SPORES.dreamsAt || touchedFamily || state.turn >= MYSTERY.dreamsByTurn) begin(state, 1, 'mystery_dreams', rand, news);
  } else if (m.chapter === 1) {
    if (since >= MYSTERY.voiceAfter && (state.weave.communedTurn >= 0 || state.spores.touched >= MYSTERY.voiceTouched)) begin(state, 2, 'mystery_voice', rand, news);
  } else if (m.chapter === 2) {
    if (state.turn >= MYSTERY.heartTurn && since >= MYSTERY.heartAfter) {
      m.heart = findHeart(state);
      m.path = pathFor(state.weave.memory);
      begin(state, 3, 'mystery_heart', rand, news);
    }
  } else if (m.chapter === 3) {
    if (since >= MYSTERY.choiceAfter) begin(state, 4, 'mystery_choice', rand, news);
  } else if (since >= MYSTERY.askAgain) {
    begin(state, 4, 'mystery_choice', rand, news);
  }
  return news;
}

/** Why the covenant can't be made, or null. */
export function covenantBlocked(state: GameState): string | null {
  const need = state.mystery.path === 'reckoning' ? MYSTERY.covenantAttitudeReckoning : MYSTERY.covenantAttitude;
  if (state.weave.attitude < need) return `The Weave must trust you first (attitude ${need}+, now ${Math.round(state.weave.attitude)})`;
  if (!livingFamily(state).some((c) => c.traits.includes('touched'))) return 'Needs a Touched member of the family to speak the covenant';
  return null;
}

export function dreamBlocked(state: GameState): string | null {
  return state.spores.colony < MYSTERY.dreamSpores ? `The colony must breathe deeper first (spores ${MYSTERY.dreamSpores}%+, now ${Math.round(state.spores.colony)}%)` : null;
}

/** An ending of the mystery. The campaign goes on, changed. */
export function applyEnding(state: GameState, id: string) {
  const m = state.mystery;
  if (m.ending || !ENDINGS[id]) return;
  m.ending = id;
  m.endingTurn = state.turn;
  const w = state.weave;
  if (id === 'covenant') {
    w.attitude = Math.max(w.attitude, 60);
    w.pactUntil = state.turn + 1000;
  } else if (id === 'last_fire') {
    if (m.heart !== null) state.tiles[m.heart].terrain = 'plains';
    w.attitude = 0;
    w.memory += 200;
    w.pactUntil = 0;
    state.spores.colony = 0;
    state.spores.touched = 0;
    for (const c of state.clans) if (!c.gone) c.opinion = Math.max(-100, c.opinion - 50);
    changeOpinion(state, 'lindqvist', -30);
  } else if (id === 'green_dream') {
    for (const c of livingFamily(state)) if (c.fate !== 'robot' && !c.traits.includes('touched')) c.traits.push('touched');
    state.spores.touched = Math.max(state.spores.touched, Math.floor(player(state).population * SPORES.touchedShareMax));
    state.spores.masks = false;
    state.spores.familyMasks = false;
    w.attitude = Math.min(100, w.attitude + 40);
    for (const h of rivalIds(state)) changeOpinion(state, h, -20);
  }
  chronicle(state, `${ENDINGS[id].name}. ${ENDINGS[id].text}`);
}
