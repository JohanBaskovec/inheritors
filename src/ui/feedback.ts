import type { GameState } from '../sim/state';
import type { BurstKind } from './mapView';
import type { SoundId } from './sfx';

const ORGANS = new Set<string>(['heart', 'spore_tower', 'digester', 'den']);

/** What an action felt like: sounds, map effects, and how hard it hits. */
export interface Cues {
  sounds: SoundId[];
  bursts: { index: number; kind: BurstKind }[];
  floats: { index: number; text: string; color: string }[];
  /** Shake the screen and buzz harder. */
  heavy: boolean;
  /** Buzz lightly. */
  light: boolean;
}

const MAX_SOUNDS = 2;
const MAX_BURSTS = 8;

/**
 * Compares the state before and after a player action and works out how to
 * make it felt. The sim stays silent; this reads only what changed.
 * `focus` is where the player was looking (the selected hex), used for
 * effects that have no tile of their own.
 */
export function diffCues(prev: GameState, next: GameState, focus: number | null): Cues {
  const sounds: SoundId[] = [];
  const bursts: Cues['bursts'] = [];
  const floats: Cues['floats'] = [];
  let heavy = false;
  let light = false;
  const sound = (id: SoundId) => {
    if (!sounds.includes(id)) sounds.push(id);
  };
  const weave = next.factionId === 'weave';

  // The map: what was built, razed, grown or cut.
  if (prev.tiles.length === next.tiles.length) {
    for (let i = 0; i < next.tiles.length; i++) {
      const a = prev.tiles[i];
      const b = next.tiles[i];
      if (a === b) continue;
      const had = bursts.length;
      if (a.building !== b.building) {
        if (b.building && ORGANS.has(b.building)) {
          sound('organ');
          bursts.push({ index: i, kind: 'organ' });
          light = true;
        } else if (b.building && !a.building) {
          sound('build');
          bursts.push({ index: i, kind: 'build' });
          light = true;
        } else if (!b.building && a.building) {
          if (a.owner !== null && b.terrain === 'forest' && a.terrain !== 'forest') {
            sound('overgrow');
            bursts.push({ index: i, kind: 'overgrow' });
          } else {
            sound('demolish');
            bursts.push({ index: i, kind: 'demolish' });
          }
          heavy = true;
        } else {
          sound('build');
          bursts.push({ index: i, kind: 'build' });
        }
      } else if (a.tier !== b.tier) {
        sound('upgrade');
        bursts.push({ index: i, kind: 'upgrade' });
        light = true;
      }
      if (bursts.length > had) continue;
      if (a.terrain !== b.terrain) {
        if (a.terrain === 'forest') {
          const burned = next.pollution > prev.pollution;
          sound(burned ? 'burn' : 'chop');
          bursts.push({ index: i, kind: burned ? 'burn' : 'clear' });
          if (burned) heavy = true;
          else light = true;
        } else if (b.terrain === 'forest') {
          if (a.owner !== null && a.owner !== b.owner) {
            sound('overgrow');
            bursts.push({ index: i, kind: 'overgrow' });
            heavy = true;
          } else {
            sound('grow');
            bursts.push({ index: i, kind: 'grow' });
            light = true;
          }
        }
      } else if (a.road !== b.road && b.road) {
        sound('road');
        bursts.push({ index: i, kind: 'road' });
      } else if (a.owner !== b.owner && b.owner !== null && a.building === b.building) {
        bursts.push({ index: i, kind: 'capture' });
      }
    }
  }

  // The family.
  const before = new Map(prev.characters.map((c) => [c.id, c]));
  for (const c of next.characters) {
    const was = before.get(c.id);
    if (!was) {
      if (c.family) sound('birth');
    } else if (was.died === null && c.died !== null) {
      sound('death');
      heavy = true;
    } else if (was.fate !== 'robot' && c.fate === 'robot') {
      sound('robot');
      heavy = true;
    }
  }

  // Politics and war.
  const lawChanged = Object.keys({ ...prev.laws, ...next.laws }).some((k) => prev.laws[k] !== next.laws[k]);
  if (lawChanged || (prev.proposal === null && next.proposal !== null)) sound('gavel');
  if (next.wars.length > prev.wars.length) {
    sound('war');
    heavy = true;
  } else if (next.wars.length < prev.wars.length) sound('peace');
  if (next.army.troops + next.army.drones > prev.army.troops + prev.army.drones) {
    sound('recruit');
    light = true;
  }

  // The clans.
  for (const c of next.clans) {
    const was = prev.clans.find((p) => p.id === c.id);
    if (!was) continue;
    if (!was.gone && c.gone) {
      sound('demolish');
      bursts.push({ index: c.village, kind: 'demolish' });
      heavy = true;
    } else if (!was.allied && c.allied) {
      sound('peace');
      bursts.push({ index: c.village, kind: 'pulse' });
    } else if (c.opinion > was.opinion) {
      bursts.push({ index: c.village, kind: 'pulse' });
      floats.push({ index: c.village, text: `+${c.opinion - was.opinion}`, color: '#f29bd0' });
    }
  }

  // Playing the Weave: spores sent among the newcomers.
  if (weave) {
    const log = next.weaveLog !== prev.weaveLog ? next.weaveLog?.[0] : undefined;
    if (log?.title === 'Overgrowth' && log.lines.some((l) => l.includes('beat back'))) {
      sound('war');
      heavy = true;
      if (focus !== null) bursts.push({ index: focus, kind: 'pulse' });
    }
    for (const [id, r] of Object.entries(next.rivals)) {
      const was = prev.rivals[id];
      if (!was) continue;
      if ((!was.pact && r.pact) || (!was.absorbed && r.absorbed)) sound('peace');
      else if ((r.fear ?? 0) > (was.fear ?? 0)) sound('storm');
      else if ((r.trust ?? 0) > (was.trust ?? 0)) sound('whisper');
    }
  }

  // Money spent or earned, shown where the player was looking.
  const spent = next.credits - prev.credits;
  const where = bursts[0]?.index ?? focus;
  if (spent !== 0 && where !== null) {
    const unit = weave ? '' : '¢';
    const color = spent > 0 ? (weave ? '#3fd0c9' : '#ffb347') : '#ff8a7a';
    floats.push({ index: where, text: `${spent > 0 ? '+' : '−'}${Math.abs(Math.round(spent))}${unit}`, color });
  }
  if (spent > 0 && !sounds.length) sound('coins');
  if (!sounds.length && (spent !== 0 || next.influence !== prev.influence)) sound('choose');

  return { sounds: sounds.slice(0, MAX_SOUNDS), bursts: bursts.slice(0, MAX_BURSTS), floats, heavy, light };
}
