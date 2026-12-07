import { houseIdOf } from './houses';
import { houseDef } from './houses';
import { player } from './factions';
import { LAW_EFFECTS } from '../data/laws';
import { DYNASTY } from '../data/dynasty';

import { SKILLS, TRAITS, type SkillId } from '../data/traits';
import type { Character, GameState } from './state';
import { withMinisters } from './court';

export function ageOf(c: Character, turn: number): number {
  return Math.floor(((c.died ?? turn) - c.born) / 4);
}

export function charById(state: GameState, id: number | null): Character | undefined {
  return id === null ? undefined : state.characters.find((c) => c.id === id);
}

export function head(state: GameState): Character | undefined {
  return charById(state, player(state).headId);
}

/** Whether a character belongs to the player's household. */
export function inFamily(state: GameState, c: Character): boolean {
  return c.household === state.playerId;
}

/** The living members of a faction's household: yours unless another is named. */
export function livingFamily(state: GameState, fid: string = state.playerId): Character[] {
  return state.characters.filter((c) => c.household === fid && c.died === null);
}

export function advisors(state: GameState, fid: string = state.playerId): Character[] {
  return state.characters.filter((c) => c.household === fid && c.fate === 'uploaded');
}

export function childrenOf(state: GameState, id: number): Character[] {
  return state.characters.filter((c) => c.parents.includes(id)).sort((a, b) => a.born - b.born || a.id - b.id);
}

/** The player's house id: its family name in lower case, e.g. 'varga'. */
export function playerHouseId(state: GameState): string {
  return houseIdOf(player(state).name.replace(/^House /, ''));
}

export function houseName(state: GameState, houseId: string): string {
  if (houseId === playerHouseId(state)) return player(state).name.replace(/^House /, '');
  if (houseId === 'colony') return '';
  return houseDef(state, houseId)?.name.replace(/^House /, '') ?? '';
}

export function fullName(state: GameState, c: Character): string {
  const family = houseName(state, c.house);
  return family ? `${c.name} ${family}` : c.name;
}

/** Skills after trait modifiers. */
export function effectiveSkills(c: Character): Record<SkillId, number> {
  const out = { ...c.skills };
  for (const t of c.traits) {
    for (const [k, v] of Object.entries(TRAITS[t]?.skills ?? {})) out[k as SkillId] += v;
  }
  for (const s of SKILLS) out[s.id] = Math.max(0, Math.min(DYNASTY.maxSkill, out[s.id]));
  return out;
}

export interface HouseEffects {
  skills: Record<SkillId, number>;
  /** Multiplies building, road and rail costs. */
  buildFactor: number;
  /** Multiplies the market price you get when selling, and pay when buying. */
  sellFactor: number;
  buyFactor: number;
  /** Multiplies the credit cost of automation upgrades. */
  upgradeFactor: number;
  /** Added to the chance of a contract offer each season. */
  offerBonus: number;
  /** Added to the colonists' mood target. */
  mood: number;
}

/** What the head of the house (helped by uploaded ancestors and its ministers) does for the colony. */
export function houseEffects(state: GameState, fid: string = state.playerId): HouseEffects {
  const h = charById(state, state.factions[fid]?.headId ?? null);
  const skills = Object.fromEntries(SKILLS.map((s) => [s.id, 0])) as Record<SkillId, number>;
  let mood = 0;
  if (h && h.died === null) {
    Object.assign(skills, effectiveSkills(h));
    for (const t of h.traits) mood += TRAITS[t]?.mood ?? 0;
    for (const a of advisors(state, fid)) {
      const as = effectiveSkills(a);
      for (const s of SKILLS) skills[s.id] += Math.floor(as[s.id] * (LAW_EFFECTS.advisorShare[state.laws.ai] ?? DYNASTY.advisorShare));
    }
  }
  withMinisters(state, fid, skills);
  const e = DYNASTY.effects;
  const trade = Math.min(e.priceEdgeMax, skills.trade * e.priceEdgePerTrade);
  return {
    skills,
    buildFactor: 1 - Math.min(e.buildDiscountMax, skills.industry * e.buildDiscountPerIndustry),
    sellFactor: 1 + trade,
    buyFactor: 1 - trade,
    upgradeFactor: (1 - Math.min(e.upgradeDiscountMax, skills.science * e.upgradeDiscountPerScience)) * (LAW_EFFECTS.upgradeFactor[state.laws.robotics] ?? 1),
    offerBonus: skills.diplomacy * e.offerChancePerDiplomacy,
    mood,
  };
}

/**
 * The next head when `deceased` dies: their eldest child's line first
 * (an eldest child who died passes the claim to their own children), then
 * their siblings' lines, then anyone else of the house's blood.
 */
export function findHeir(state: GameState, deceasedId: number): Character | null {
  const dead = charById(state, deceasedId);
  const household = dead?.household ?? state.playerId;
  // Of the blood: born to the house (the house's id is its family name's).
  const blood = household;
  // The undying inherit only where the law gives them full rights.
  const alive = (c: Character) => c.died === null && c.household === household && (c.fate !== 'robot' || state.laws.undying === 'full');
  const line = (id: number, seen: Set<number>): Character | null => {
    for (const child of childrenOf(state, id)) {
      if (seen.has(child.id)) continue;
      seen.add(child.id);
      if (alive(child)) return child;
      const deeper = line(child.id, seen);
      if (deeper) return deeper;
    }
    return null;
  };
  const seen = new Set<number>([deceasedId]);
  const direct = line(deceasedId, seen);
  if (direct) return direct;
  for (const p of dead?.parents ?? []) {
    const sibling = line(p, seen);
    if (sibling) return sibling;
  }
  const rest = state.characters
    .filter((c) => alive(c) && c.house === blood && c.id !== deceasedId)
    .sort((a, b) => a.born - b.born);
  return rest[0] ?? null;
}

export function chronicle(state: GameState, text: string) {
  state.chronicle.push({ turn: state.turn, text });
  if (state.chronicle.length > DYNASTY.chronicleLength) state.chronicle.shift();
}
