import { sees } from '../sim/fog';
import { player, rivalHouses } from '../sim/factions';
import { BUILDINGS } from '../data/buildings';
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
  const weave = player(next).kind === 'weave';

  // The map: what was built, razed, grown or cut.
  if (prev.tiles.length === next.tiles.length) {
    for (let i = 0; i < next.tiles.length; i++) {
      const a = prev.tiles[i];
      const b = next.tiles[i];
      if (a === b) continue;
      // What happens out of sight goes unseen and unheard.
      if (!sees(next, i, next.playerId)) continue;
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
      } else if (!!a.paused !== !!b.paused) {
        sound('choose');
        bursts.push({ index: i, kind: 'pulse' });
      } else if (a.tier !== b.tier) {
        sound('upgrade');
        bursts.push({ index: i, kind: 'upgrade' });
        light = true;
      }
      if (bursts.length > had) continue;
      if (a.terrain !== b.terrain) {
        if (a.terrain === 'forest') {
          const burned = player(next).pollution > player(prev).pollution;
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
      } else if (!a.owner && b.owner === next.playerId && !b.building && !b.road) {
        sound('choose');
        bursts.push({ index: i, kind: 'pulse' });
      } else if (a.owner !== b.owner && b.owner !== null && a.building && a.building === b.building) {
        bursts.push({ index: i, kind: 'capture' });
      }
    }
  }

  // The family.
  const before = new Map(prev.characters.map((c) => [c.id, c]));
  for (const c of next.characters) {
    const was = before.get(c.id);
    if (!was) {
      if (c.household === next.playerId) sound('birth');
    } else if (was.died === null && c.died !== null && c.household === next.playerId) {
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
  if (player(next).army.troops + player(next).army.drones > player(prev).army.troops + player(prev).army.drones) {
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
    for (const [id, r] of Object.entries(next.factions)) {
      const was = prev.factions[id];
      if (!was) continue;
      if ((!was.pact && r.pact) || (!was.absorbed && r.absorbed)) sound('peace');
      else if ((r.fear ?? 0) > (was.fear ?? 0)) sound('storm');
      else if ((r.trust ?? 0) > (was.trust ?? 0)) sound('whisper');
    }
  }

  // Money spent or earned, shown where the player was looking.
  const spent = player(next).credits - player(prev).credits;
  const where = bursts[0]?.index ?? focus;
  if (spent !== 0 && where !== null) {
    const unit = weave ? '' : '¢';
    const color = spent > 0 ? (weave ? '#3fd0c9' : '#ffb347') : '#ff8a7a';
    floats.push({ index: where, text: `${spent > 0 ? '+' : '−'}${Math.abs(Math.round(spent))}${unit}`, color });
  }
  if (spent > 0 && !sounds.length) sound('coins');
  if (!sounds.length && (spent !== 0 || player(next).influence !== player(prev).influence)) sound('choose');

  return { sounds: sounds.slice(0, MAX_SOUNDS), bursts: bursts.slice(0, MAX_BURSTS), floats, heavy, light };
}

const nameOf = (id: string) => (BUILDINGS[id as keyof typeof BUILDINGS]?.name ?? id).toLowerCase();

/** A few words on what an action did, for the Undo button: "build smelter". */
export function describeAction(prev: GameState, next: GameState): string {
  if (prev.tiles.length === next.tiles.length) {
    for (let i = 0; i < next.tiles.length; i++) {
      const a = prev.tiles[i];
      const b = next.tiles[i];
      if (a === b) continue;
      if (!a.building && b.building) return `${player(next).kind === 'weave' ? 'grow' : 'build'} ${nameOf(b.building)}`;
      if (a.building && !b.building) return `demolish ${nameOf(a.building)}`;
      if (a.building && a.tier !== b.tier) return `upgrade ${nameOf(a.building)}`;
      if (a.building && !a.paused && b.paused) return `pause ${nameOf(a.building)}`;
      if (a.building && a.paused && !b.paused) return `resume ${nameOf(a.building)}`;
      if (a.road !== b.road) return b.road ? (a.road ? `upgrade ${b.road}` : `build ${b.road}`) : `remove ${a.road}`;
      if (a.terrain === 'forest' && b.terrain !== 'forest') return player(next).pollution > player(prev).pollution ? 'burn forest' : 'clear forest';
      if (a.terrain !== 'forest' && b.terrain === 'forest') return 'grow forest';
      if (!a.owner && b.owner === next.playerId) return 'claim land';
    }
  }
  if (player(prev).orders !== player(next).orders && JSON.stringify(player(prev).orders) !== JSON.stringify(player(next).orders)) return 'market order';
  if (next.contracts.length > prev.contracts.length) return 'accept contract';
  if (next.offers.length < prev.offers.length) return 'decline offer';
  if (prev.proposal !== next.proposal) return next.proposal ? 'council motion' : 'withdraw motion';
  if (next.wars.length > prev.wars.length) return 'declare war';
  if (next.wars.length < prev.wars.length) return 'make peace';
  const army = (s: GameState) => player(s).army.troops + player(s).army.drones;
  if (army(next) > army(prev)) return 'recruit';
  if (army(next) < army(prev)) return 'disband';
  if (player(prev).army.target !== player(next).army.target) return player(next).army.target === null ? 'recall army' : 'besiege';
  if (player(prev).army.commanderId !== player(next).army.commanderId) return 'commander';
  if (JSON.stringify(prev.clans) !== JSON.stringify(next.clans)) return 'clan dealings';
  if (JSON.stringify(prev.spores) !== JSON.stringify(next.spores)) return 'masks';
  if (JSON.stringify(rivalHouses(prev)) !== JSON.stringify(rivalHouses(next))) return player(next).kind === 'weave' ? 'spores' : 'dealings';
  return 'last action';
}
