import { player } from './factions';
import { BUILDINGS } from '../data/buildings';
import { CLANS } from '../data/clans';
import { hiredWorkers } from './clans';
import { weaveDead } from './mystery';
import { SPORES, WEAVE_AI, weaveMood } from '../data/weave';
import type { ActionResult } from './actions';
import { ageOf, chronicle, fullName, livingFamily } from './family';
import { distance, neighbors, toCoord } from './hex';
import { recipeAt } from './recipe';
import { stateRand } from './rng';
import type { Character, EventChoice, GameState } from './state';
import { forestNeighbours, weaveHealth } from './weave';

/** Exposure the colony would gain this season, before masks. */
export function exposureGain(state: GameState): number {
  if (weaveDead(state)) return 0;
  let gain = 0;
  state.tiles.forEach((t, i) => {
    if (!t.building || t.owner !== state.playerId) return;
    const crew = recipeAt(state, i).crew;
    if (t.building === 'harvester') gain += crew * SPORES.perHarvesterCrew;
    else if (crew && neighbors(i, state.width, state.height).some((n) => state.tiles[n].terrain === 'forest')) gain += crew * SPORES.perEdgeCrew;
  });
  gain += towerExposure(state);
  // Hired Vael take the forest jobs; the spores are nothing new to them.
  return Math.max(0, gain - hiredWorkers(state) * CLANS.sporesPerHired);
}

/** The Weave's spore towers near your holdings, in the house campaign. */
export function towerExposure(state: GameState): number {
  if (player(state).kind === 'weave') return 0;
  const held = state.tiles.flatMap((t, i) => (t.owner === state.playerId && t.building ? [toCoord(i, state.width)] : []));
  const towers = state.tiles.filter((t, i) => t.building === 'spore_tower' && !t.owner && held.some((h) => distance(h, toCoord(i, state.width)) <= WEAVE_AI.towerRadius)).length;
  return Math.min(WEAVE_AI.towersPerHouse, towers) * WEAVE_AI.towerExposure;
}

export function maskCost(state: GameState): number {
  return (state.spores.masks ? Math.ceil(player(state).population * SPORES.maskCostPerColonist) : 0) + (state.spores.familyMasks ? SPORES.familyMaskCost : 0);
}

/** Family members who hear the Weave. */
export function voices(state: GameState): Character[] {
  return livingFamily(state).filter((c) => c.traits.includes('touched'));
}

/** Whether anyone can tell you what the Weave really thinks. */
export function hearsWeave(state: GameState): boolean {
  return voices(state).length > 0 || state.spores.touched > 0;
}

export function setMasks(state: GameState, who: 'colony' | 'family', on: boolean): ActionResult {
  const next = structuredClone(state);
  if (who === 'colony') next.spores.masks = on;
  else next.spores.familyMasks = on;
  return { ok: true, state: next };
}

/**
 * One season of spores: masks are paid for, the colony and the family breathe,
 * colonists and family members become Touched. Returns news lines.
 */
export function sporeSeason(state: GameState, rand: () => number): string[] {
  const news: string[] = [];
  const s = state.spores;
  const cost = maskCost(state);
  if (cost) {
    if (player(state).credits >= cost) player(state).credits -= cost;
    else {
      s.masks = false;
      s.familyMasks = false;
      news.push('There was no money for masks; the filters came off.');
    }
  }
  const raw = exposureGain(state);
  const gain = raw * (s.masks ? SPORES.maskShare : 1);
  s.colony = Math.max(0, Math.min(100, Math.round((s.colony + gain - SPORES.decay) * 10) / 10));

  const maxTouched = Math.floor(player(state).population * SPORES.touchedShareMax);
  if (s.colony >= SPORES.touchedAt && s.touched < maxTouched && rand() < SPORES.touchChance) {
    s.touched += 1;
    news.push(s.touched === 1 ? 'A colonist has begun to speak for the forest. The Touched are among you.' : 'Another colonist has become Touched.');
    if (s.touched === 1) chronicle(state, 'The first of your colonists became Touched.');
  }
  s.touched = Math.min(s.touched, player(state).population);
  if (s.touched) state.weave.attitude = Math.min(100, state.weave.attitude + s.touched * SPORES.attitudePerTouched);

  const familyGain = s.familyMasks ? 0 : raw * SPORES.familyShare + (s.colony >= SPORES.whispersAt ? 1 : 0);
  for (const c of livingFamily(state)) {
    // Robot bodies don't breathe.
    if (c.traits.includes('touched') || c.fate === 'robot') continue;
    c.exposure = Math.max(0, Math.min(SPORES.personTouchedAt, Math.round(((c.exposure ?? 0) + familyGain - (s.familyMasks ? SPORES.decay : 0)) * 10) / 10));
    if (c.exposure >= SPORES.personTouchedAt) {
      c.traits.push('touched');
      const line = `${fullName(state, c)} has become Touched: the Weave speaks through ${c.sex === 'f' ? 'her' : 'him'} now.`;
      chronicle(state, line);
      news.push(line);
    }
  }
  return news;
}

/** Mood lost to fear of the Touched. */
export function touchedMood(state: GameState): number {
  return Math.round(state.spores.touched * SPORES.moodPerTouched);
}

export function canCommune(state: GameState): string | null {
  if (weaveDead(state)) return 'The Weave is silent';
  if (!voices(state).length) return 'Needs a Touched member of the family';
  if (state.turn - state.weave.communedTurn < SPORES.communeEvery) return 'The Weave thinks slowly: once a year';
  if (state.events.some((e) => e.defId === 'commune')) return 'A communion is already under way';
  return null;
}

/**
 * Communion: a Touched family member sinks into the spores and the Weave
 * answers. The card offers pacts, offerings and requests, each with its cost.
 */
export function commune(state: GameState): ActionResult {
  const error = canCommune(state);
  if (error) return { ok: false, error };
  const next = structuredClone(state);
  communionCard(next);
  return { ok: true, state: next };
}

/** Puts a communion card on the table, through the first Touched voice; `opening` when the Weave called. */
export function communionCard(next: GameState, opening?: string) {
  const voice = voices(next)[0];
  next.weave.communedTurn = next.turn;
  const w = next.weave;
  const biomass = next.tiles.reduce((sum, t) => sum + (t.stock.biomass ?? 0), 0);
  const edge = forestNeighbours(next);
  const rand = stateRand(next);
  const choices: EventChoice[] = [];
  if (w.pactUntil <= next.turn) {
    choices.push({
      label: 'Swear the pact of the green',
      effects: [
        { kind: 'weave', amount: SPORES.pactGain },
        { kind: 'pact', seasons: SPORES.pactSeasons },
        { kind: 'note', text: `Promise not to clear or burn its forest for ${SPORES.pactSeasons} seasons; breaking it costs ${SPORES.pactBreak} attitude` },
      ],
    });
  }
  if (edge.length) {
    const i = edge[Math.floor(rand() * edge.length)];
    choices.push({
      label: `Tear down the ${BUILDINGS[next.tiles[i].building!].name.toLowerCase()} at its edge`,
      effects: [{ kind: 'destroy', index: i }, { kind: 'weave', amount: SPORES.moveGain }],
    });
  }
  choices.push({
    label: 'Return biomass to the soil',
    effects: [{ kind: 'goods', resource: 'biomass', amount: -SPORES.offeringBiomass }, { kind: 'weave', amount: SPORES.offeringGain }],
    locked: biomass < SPORES.offeringBiomass ? `Needs ${SPORES.offeringBiomass} biomass in store, you have ${biomass}` : undefined,
  });
  choices.push({
    label: 'Ask for its gifts',
    effects: [
      { kind: 'goods', resource: 'biomass', amount: 15 },
      { kind: 'goods', resource: 'medicine', amount: 4 },
      { kind: 'weave', amount: -SPORES.giftsCost },
    ],
    locked: w.attitude < SPORES.giftsMinAttitude ? 'It gives nothing to those it does not trust' : undefined,
  });
  choices.push({ label: 'Only listen', effects: [{ kind: 'note', text: 'Nothing is promised' }] });
  const memory = w.memory < 20 ? 'barely knows your house' : w.memory < 80 ? 'remembers every cut your house has made' : 'remembers your house as a fire that walks';
  next.events.unshift({
    id: next.nextEventId++,
    defId: 'commune',
    title: 'Communion',
    text: `${opening ? `${opening} ` : ''}${voice.name}, ${ageOf(voice, next.turn)}, sinks into the spores. The Weave is ${weaveMood(w.attitude)} (${Math.round(w.attitude)}), its forest at ${weaveHealth(next)}%. It ${memory}.`,
    subjectId: voice.id,
    choices,
  });
}

/** Breaking the pact of the green. */
export function breakPact(state: GameState) {
  if (state.weave.pactUntil <= state.turn) return;
  state.weave.pactUntil = 0;
  state.weave.attitude = Math.max(-100, state.weave.attitude - SPORES.pactBreak);
  state.weave.memory += SPORES.pactBreak;
  chronicle(state, 'Your house broke its pact with the Weave.');
}

export const pactActive = (state: GameState) => state.weave.pactUntil > state.turn;
