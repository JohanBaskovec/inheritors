import { houseDef } from './houses';
import { player } from './factions';
import { releaseIfEmpty } from './land';
import { ENDINGS } from '../data/mystery';
import { applyEnding } from './mystery';
import { enforceUndying, mayLead, partsInStore, robotBlocked, takeParts } from './undying';
import { changeClanOpinion } from './clans';
import { BUILDINGS } from '../data/buildings';

import { LAW_BY_ID } from '../data/laws';
import { RESOURCES, type ResourceId } from '../data/resources';
import { SKILLS, TRAITS, type SkillId } from '../data/traits';
import { changeOpinion } from './contracts';
import { charById, chronicle, fullName, livingFamily } from './family';
import { breakPact } from './spores';
import { killRivalHead, rival } from './rivals';
import { endWarWith, federationJoins, joinWar } from './war';
import { isMember, rejoin } from './federation';
import { releaseIn } from './court';
import { endDeal, makeDeal, offerBlock, wed, type Offer } from './diplomacy';
import { stateRand } from './rng';
import type { Character, GameState } from './state';

/**
 * What a choice does. Effects are data so the card can describe them before
 * the player commits; random outcomes are rolled when the card is made.
 */
export type Effect =
  | { kind: 'credits'; amount: number }
  | { kind: 'mood'; amount: number }
  | { kind: 'population'; amount: number }
  | { kind: 'goods'; resource: ResourceId; amount: number }
  | { kind: 'opinion'; houseId: string; amount: number }
  | { kind: 'skill'; who: number; skill: SkillId; amount: number }
  | { kind: 'trait'; who: number; trait: string }
  | { kind: 'educate'; who: number; path: string }
  | { kind: 'fate'; who: number; fate: 'gone' | 'uploaded' | 'robot'; lead?: boolean }
  /** An ending of the mystery of the Weave. */
  | { kind: 'ending'; id: string }
  /** Wear on a robot body. */
  | { kind: 'wear'; who: number; amount: number }
  /** Hands the house to someone (the heir, from an undying head). */
  | { kind: 'head'; who: number }
  | { kind: 'die'; who: number }
  | { kind: 'marry'; who: number; spouse: Omit<Character, 'id'> }
  | { kind: 'chance'; percent: number; roll: number; success: Effect[]; failure: Effect[]; successText: string; failureText: string }
  | { kind: 'chronicle'; text: string }
  | { kind: 'note'; text: string }
  | { kind: 'influence'; amount: number }
  | { kind: 'law'; lawId: string; option: string }
  | { kind: 'rival'; houseId: string; wealth?: number; troopsShare?: number; scandal?: number; killHead?: boolean }
  | { kind: 'claim'; houseId: string; on: 'them' | 'you' }
  /** Ends a war. Positive credits are tribute paid to you; negative, what you paid (charged by a credits effect). */
  | { kind: 'peace'; houseId: string; credits: number }
  /** Joins the side of the war that called you. */
  | { kind: 'joinWar'; warId: number; side?: 'attackers' | 'defenders' }
  /** An offer from another house, agreed; an agreement ended; two people of different houses wed. */
  | { kind: 'deal'; from: string; offer: Offer }
  | { kind: 'endDeal'; dealId: number }
  /** Council outcomes: a house let back in; every member joins a war. */
  | { kind: 'readmit'; houseId: string }
  | { kind: 'federationWar'; warId: number }
  | { kind: 'wed'; who: number; spouse: number }
  /** A courtier's new wage, a change in loyalty, or their dismissal. */
  | { kind: 'courtier'; who: number; wage?: number; loyalty?: number; dismiss?: boolean }
  /** The Weave's attitude toward you. Negative amounts are remembered. */
  | { kind: 'weave'; amount: number }
  /** A forest hex becomes plains; `harm` hurts the Weave. */
  | { kind: 'clear'; index: number; harm: number }
  /** A building is destroyed. */
  | { kind: 'destroy'; index: number }
  | { kind: 'troops'; amount: number }
  /** A promise to the Weave not to clear or burn its forest. */
  | { kind: 'pact'; seasons: number }
  /** Spores breathed by the colony (and the unmasked family). */
  | { kind: 'spores'; amount: number }
  /** A native clan's opinion of you. */
  | { kind: 'clan'; clanId: string; amount: number };

export function describe(state: GameState, e: Effect): string | null {
  const who = (id: number) => {
    const c = charById(state, id);
    return c ? c.name : 'someone';
  };
  const signed = (n: number) => (n > 0 ? `+${n}` : `−${-n}`);
  switch (e.kind) {
    case 'credits':
      return `${signed(e.amount)} credits`;
    case 'mood':
      return `Colonist mood ${signed(e.amount)}`;
    case 'population':
      return `${signed(e.amount)} colonists`;
    case 'goods':
      return `${signed(e.amount)} ${RESOURCES[e.resource].name.toLowerCase()}`;
    case 'opinion':
      return `${houseDef(state, e.houseId)?.name ?? e.houseId} opinion ${signed(e.amount)}`;
    case 'skill':
      return `${who(e.who)}: ${SKILLS.find((s) => s.id === e.skill)!.name} ${signed(e.amount)}`;
    case 'trait':
      return `${who(e.who)} becomes ${TRAITS[e.trait].name.toLowerCase()}`;
    case 'educate':
      return null;
    case 'fate':
      if (e.fate === 'robot') return `${who(e.who)} lives on in a robot body${e.lead ? ' and keeps leading the house' : ''}`;
      return e.fate === 'uploaded' ? `${who(e.who)} lives on as an AI advisor` : null;
    case 'head':
      return `${who(e.who)} leads the house`;
    case 'wear':
      return null;
    case 'ending':
      return `Ending: ${ENDINGS[e.id]?.name ?? e.id}`;
    case 'die':
      return `${who(e.who)} dies`;
    case 'marry':
      return `${who(e.who)} marries ${e.spouse.name}`;
    case 'chance':
      return `${e.percent}% chance: ${e.successText}; otherwise ${e.failureText}`;
    case 'chronicle':
      return null;
    case 'note':
      return e.text;
    case 'influence':
      return `${signed(e.amount)} influence`;
    case 'rival': {
      const name = houseDef(state, e.houseId)?.name ?? e.houseId;
      if (e.killHead) return `the head of ${name} dies`;
      if (e.scandal) return `${name} loses a council seat for ${e.scandal} seasons`;
      const bits = [];
      if (e.wealth) bits.push(`${signed(e.wealth)} credits`);
      if (e.troopsShare) bits.push(`${signed(-Math.round(e.troopsShare * 100))}% troops`);
      return `${name}: ${bits.join(', ')}`;
    }
    case 'weave':
      return `The Weave ${e.amount > 0 ? 'warms' : 'cools'} toward you`;
    case 'clear':
      return e.harm ? 'A forest hex burns (the Weave remembers)' : 'A forest hex opens to plains';
    case 'destroy': {
      const b = state.tiles[e.index]?.building;
      return b ? `Lose the ${BUILDINGS[b].name.toLowerCase()}` : null;
    }
    case 'troops':
      return `${signed(e.amount)} troops`;
    case 'pact':
      return `A pact for ${e.seasons} seasons`;
    case 'spores':
      return `Spore exposure ${signed(e.amount)}`;
    case 'clan':
      return `${state.clans.find((c) => c.id === e.clanId)?.name ?? 'The clan'} opinion ${signed(e.amount)}`;
    case 'peace':
      return e.credits > 0 ? `Peace with ${houseDef(state, e.houseId)?.name}, +${e.credits} credits` : `Peace with ${houseDef(state, e.houseId)?.name}`;
    case 'joinWar':
      return 'Your house goes to war at their side';
    case 'deal':
      return null;
    case 'readmit':
      return `${state.factions[e.houseId]?.name ?? 'The house'} rejoins the federation`;
    case 'federationWar':
      return 'Every member goes to war';
    case 'endDeal':
      return 'The pact is broken';
    case 'wed':
      return `${who(e.who)} marries ${who(e.spouse)}`;
    case 'courtier': {
      if (e.dismiss) return `${who(e.who)} leaves your court`;
      const bits = [];
      if (e.wage !== undefined) bits.push(`wage ${e.wage} a season`);
      if (e.loyalty) bits.push(`loyalty ${signed(e.loyalty)}`);
      return `${who(e.who)}: ${bits.join(', ')}`;
    }
    case 'claim':
      return e.on === 'them' ? `A claim on ${houseDef(state, e.houseId)?.name}` : `${houseDef(state, e.houseId)?.name} gains a claim on you`;
    case 'law':
      return `${LAW_BY_ID[e.lawId].name} becomes ${LAW_BY_ID[e.lawId].options.find((o) => o.id === e.option)!.name.toLowerCase()}`;
  }
}

/** Whether a choice can be taken right now, e.g. enough credits. */
export function blocked(state: GameState, effects: Effect[]): string | null {
  const cost = effects.reduce((sum, e) => sum + (e.kind === 'credits' && e.amount < 0 ? -e.amount : 0), 0);
  if (cost > player(state).credits) return `Costs ${cost} credits, you have ${player(state).credits}`;
  const influence = effects.reduce((sum, e) => sum + (e.kind === 'influence' && e.amount < 0 ? -e.amount : 0), 0);
  if (influence > player(state).influence) return `Needs ${influence} influence, you have ${player(state).influence}`;
  const troops = effects.reduce((sum, e) => sum + (e.kind === 'troops' && e.amount < 0 ? -e.amount : 0), 0);
  if (troops > player(state).army.troops) return `Needs ${troops} troops, you have ${player(state).army.troops}`;
  if (state.laws.ai === 'banned' && effects.some((e) => e.kind === 'fate' && e.fate === 'uploaded')) return 'The council has banned uploads';
  if (effects.some((e) => e.kind === 'fate' && e.fate === 'robot')) {
    const why = robotBlocked(state);
    if (why) return why;
  }
  for (const e of effects) {
    if (e.kind !== 'goods' || e.amount >= 0 || e.resource !== 'parts') continue;
    const have = partsInStore(state);
    if (have < -e.amount) return `Needs ${-e.amount} machine parts in store, you have ${have}`;
  }
  return null;
}

export function addGoods(state: GameState, resource: ResourceId, amount: number) {
  // Delivered to the landing site, or the first building.
  const at = state.tiles[player(state).capital].building ? player(state).capital : state.tiles.findIndex((t) => t.building && t.owner === state.playerId);
  if (at < 0) return;
  const stock = state.tiles[at].stock;
  stock[resource] = Math.max(0, (stock[resource] ?? 0) + amount);
}

export function applyEffects(state: GameState, effects: Effect[]) {
  for (const e of effects) {
    const c = 'who' in e ? charById(state, e.who) : undefined;
    switch (e.kind) {
      case 'credits':
        player(state).credits = Math.max(0, player(state).credits + e.amount);
        break;
      case 'mood':
        player(state).mood = Math.max(0, Math.min(100, player(state).mood + e.amount));
        break;
      case 'population':
        player(state).population = Math.max(0, player(state).population + e.amount);
        break;
      case 'goods':
        if (e.resource === 'parts' && e.amount < 0) takeParts(state, -e.amount);
        else addGoods(state, e.resource, e.amount);
        break;
      case 'opinion':
        changeOpinion(state, e.houseId, e.amount);
        break;
      case 'skill':
        if (c) c.skills[e.skill] = Math.max(0, c.skills[e.skill] + e.amount);
        break;
      case 'trait':
        if (c && !c.traits.includes(e.trait)) {
          const opposite = TRAITS[e.trait].opposite;
          c.traits = c.traits.filter((t) => t !== opposite);
          c.traits.push(e.trait);
        }
        break;
      case 'educate':
        if (c) {
          c.educated = true;
          c.education = e.path;
        }
        break;
      case 'fate':
        if (c) {
          c.fate = e.fate;
          if (e.fate === 'uploaded') chronicle(state, `The mind of ${fullName(state, c)} was uploaded. They advise the house still.`);
          if (e.fate === 'robot') {
            c.died = null;
            c.wear = 0;
            chronicle(state, `${fullName(state, c)} returned in a robot body.`);
            if (e.lead && mayLead(state)) {
              player(state).headId = c.id;
              chronicle(state, `${fullName(state, c)} kept the leadership of the house.`);
            }
          }
        }
        break;
      case 'ending':
        applyEnding(state, e.id);
        break;
      case 'wear':
        if (c && c.fate === 'robot') c.wear = Math.max(0, Math.min(100, (c.wear ?? 0) + e.amount));
        break;
      case 'head':
        if (c && c.died === null && c.household === state.playerId) {
          player(state).headId = c.id;
          chronicle(state, `${fullName(state, c)} now leads the house.`);
        }
        break;
      case 'die':
        // Deaths are announced by the event system, which also handles succession.
        if (c && c.died === null) c.died = state.turn;
        break;
      case 'marry':
        if (c && c.died === null && c.spouse === null) {
          const spouse: Character = { ...structuredClone(e.spouse), id: state.nextCharId++, spouse: c.id, household: c.household };
          state.characters.push(spouse);
          c.spouse = spouse.id;
          chronicle(state, `${fullName(state, c)} married ${fullName(state, spouse)}.`);
          // Marrying into a rival house gives a claim on it.
          if (rival(state, spouse.house) && !state.claims.includes(spouse.house)) state.claims.push(spouse.house);
        }
        break;
      case 'chance':
        applyEffects(state, e.roll < e.percent / 100 ? e.success : e.failure);
        break;
      case 'chronicle':
        chronicle(state, e.text);
        break;
      case 'note':
        break;
      case 'influence':
        player(state).influence = Math.max(0, player(state).influence + e.amount);
        break;
      case 'rival': {
        const r = rival(state, e.houseId);
        if (!r) break;
        if (e.wealth) r.credits = Math.max(0, r.credits + e.wealth);
        if (e.troopsShare) r.army.troops = Math.max(0, Math.round(r.army.troops * (1 - e.troopsShare)));
        if (e.scandal) r.scandal = Math.max(r.scandal, e.scandal);
        if (e.killHead) killRivalHead(state, e.houseId, stateRand(state));
        break;
      }
      case 'weave':
        state.weave.attitude = Math.max(-100, Math.min(100, state.weave.attitude + e.amount));
        if (e.amount < 0) state.weave.memory -= e.amount;
        break;
      case 'clear':
        if (state.tiles[e.index]?.terrain === 'forest') {
          if (e.harm) breakPact(state);
          state.tiles[e.index].terrain = 'plains';
          state.weave.attitude = Math.max(-100, state.weave.attitude - e.harm);
          state.weave.memory += e.harm;
        }
        break;
      case 'destroy': {
        const t = state.tiles[e.index];
        if (t?.building) {
          chronicle(state, `Your ${BUILDINGS[t.building].name.toLowerCase()} was lost.`);
          t.building = null;
          t.tier = 'manual';
          t.stock = {};
          delete t.paused;
          releaseIfEmpty(state, e.index);
        }
        break;
      }
      case 'troops':
        player(state).army.troops = Math.max(0, player(state).army.troops + e.amount);
        break;
      case 'pact':
        state.weave.pactUntil = state.turn + e.seasons;
        chronicle(state, 'Your house swore the pact of the green with the Weave.');
        break;
      case 'clan':
        changeClanOpinion(state, e.clanId, e.amount);
        break;
      case 'spores':
        state.spores.colony = Math.max(0, Math.min(100, state.spores.colony + e.amount));
        if (!state.spores.familyMasks) for (const m of livingFamily(state)) m.exposure = Math.min(100, (m.exposure ?? 0) + e.amount / 2);
        break;
      case 'peace':
        endWarWith(state, e.houseId, e.credits);
        break;
      case 'readmit':
        if (!isMember(state, e.houseId) && state.factions[e.houseId] && !state.factions[e.houseId].gone) rejoin(state, e.houseId);
        break;
      case 'federationWar': {
        const w = state.wars.find((x) => x.id === e.warId);
        if (w) federationJoins(state, w, []);
        break;
      }
      case 'deal':
        if (!offerBlock(state, e.from, state.playerId, e.offer)) makeDeal(state, e.from, state.playerId, e.offer);
        break;
      case 'endDeal': {
        const d = state.deals.find((x) => x.id === e.dealId);
        if (d) endDeal(state, d);
        break;
      }
      case 'wed': {
        const a = charById(state, e.who);
        const b = charById(state, e.spouse);
        if (a && b && a.died === null && b.died === null && b.spouse === null) {
          wed(state, a, b);
          chronicle(state, `${fullName(state, a)} married ${fullName(state, b)}.`);
        }
        break;
      }
      case 'courtier': {
        const c = charById(state, e.who);
        if (!c || c.died !== null || c.employer !== state.playerId) break;
        if (e.dismiss) {
          releaseIn(state, c);
          break;
        }
        if (e.wage !== undefined) c.wage = e.wage;
        if (e.loyalty && c.loyalty !== undefined) c.loyalty = Math.max(0, Math.min(100, c.loyalty + e.loyalty));
        break;
      }
      case 'joinWar': {
        const w = state.wars.find((x) => x.id === e.warId);
        if (w) joinWar(state, w, state.playerId, e.side ?? 'defenders');
        break;
      }
      case 'claim': {
        const list = e.on === 'them' ? state.claims : state.grievances;
        if (!list.includes(e.houseId)) list.push(e.houseId);
        break;
      }
      case 'law':
        state.laws[e.lawId] = e.option;
        chronicle(state, `The council voted: ${LAW_BY_ID[e.lawId].name.toLowerCase()} is now ${LAW_BY_ID[e.lawId].options.find((o) => o.id === e.option)!.name.toLowerCase()}.`);
        enforceUndying(state);
        break;
    }
  }
}
