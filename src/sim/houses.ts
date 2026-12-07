import { AGENDAS, HOUSE_COLORS, HOUSE_NAMES, RIVAL_COUNT, type HouseDef } from '../data/houses';
import { rngNext } from './rng';
import type { GameState } from './state';

/**
 * The houses of a campaign, made from its seed: your family's name, and the
 * rival houses with their names, banners and agendas. Drawn from a stream of
 * their own, so the map is the same whatever the houses are.
 */
export interface Founders {
  /** Your house's family name. */
  player: string;
  rivals: HouseDef[];
}

export function founders(seed: number): Founders {
  let r = (seed ^ 0x40a5) >>> 0;
  const rand = () => {
    const [v, next] = rngNext(r);
    r = next;
    return v;
  };
  const shuffled = <T>(list: T[]): T[] => {
    const out = [...list];
    for (let k = out.length - 1; k > 0; k--) {
      const j = Math.floor(rand() * (k + 1));
      [out[k], out[j]] = [out[j], out[k]];
    }
    return out;
  };
  const names = shuffled(HOUSE_NAMES);
  const agendas = shuffled(AGENDAS);
  const colors = shuffled(HOUSE_COLORS);
  const within = ([lo, hi]: [number, number]) => Math.round((lo + rand() * (hi - lo)) * 100) / 100;
  const rivals = Array.from({ length: RIVAL_COUNT }, (_, k): HouseDef => {
    const name = names[k + 1];
    const a = agendas[k % agendas.length];
    return {
      id: houseIdOf(name),
      name: `House ${name}`,
      color: colors[k % colors.length],
      wants: [...a.wants],
      agenda: a.name,
      agendaText: a.text,
      laws: a.laws,
      aggression: within(a.aggression),
      cunning: within(a.cunning),
      focus: [...a.focus],
    };
  });
  return { player: names[0], rivals };
}

/** A house's id from its family name. */
export function houseIdOf(name: string): string {
  return name.toLowerCase().replace(/[^a-z]/g, '');
}

/** The rival houses of this campaign, in seating order. */
export function houseDefs(state: GameState): HouseDef[] {
  return state.houseDefs;
}

/** A rival house's definition. */
export function houseDef(state: GameState, id: string): HouseDef {
  return state.houseDefs.find((h) => h.id === id)!;
}
