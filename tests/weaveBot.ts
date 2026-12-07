import { holdings as holdingsOf } from '../src/sim/factions';
import { player } from '../src/sim/factions';
// A simple player for the Weave campaign, for balance checks.
import { BUILDINGS, type BuildingId } from '../src/data/buildings';
import { WEAVE_PLAY as W } from '../src/data/weavePlay';
import { resolveEvent } from '../src/sim/events';
import { distance, neighbors, toCoord } from '../src/sim/hex';
import type { GameState } from '../src/sim/state';
import {
  canGrow,
  canGrowOrgan,
  canOvergrow,
  core,
  endWeaveTurn,
  grow,
  growOrgan,
  liveHouses,
  offerPact,
  overgrow,
  overgrowOdds,
  pactBlocked,
  storm,
  whisper,
} from '../src/sim/weavePlay';

type Act = (s: GameState) => { ok: boolean; state?: GameState };
function tryAct(s: GameState, act: Act): GameState {
  const r = act(s);
  return r.ok && r.state ? r.state : s;
}

const count = (s: GameState, id: BuildingId) => s.tiles.filter((t) => t.building === id).length;

function organSpot(s: GameState, id: BuildingId, near: number[]): number | null {
  const joined = [...core(s)].filter((i) => canGrowOrgan(s, i, id) === null);
  if (!joined.length) return null;
  if (!near.length) return joined[0];
  const d = (i: number) => Math.min(...near.map((n) => distance(toCoord(i, s.width), toCoord(n, s.width))));
  return joined.sort((a, b) => d(a) - d(b))[0];
}

export function weaveYear(s: GameState): GameState {
  for (const e of [...s.events]) {
    const r = resolveEvent(s, e.id, 0);
    if (r.ok) s = r.state;
  }
  const heart = s.mystery.heart!;
  const targets = liveHouses(s).filter(([, r]) => !r.absorbed && !r.pact);
  const holdings = targets.flatMap(([id]) => holdingsOf(s, id).map((h) => h.index));
  // Defend the heart when threatened, and keep one den by it.
  const heartDens = () => s.tiles.filter((t, i) => t.building === 'den' && distance(toCoord(i, s.width), toCoord(heart, s.width)) <= W.denRadius).length;
  if (s.threat || heartDens() === 0) {
    const i = organSpot(s, 'den', [heart]);
    if (i !== null) s = tryAct(s, (x) => growOrgan(x, i, 'den'));
    if (s.threat) s = tryAct(s, (x) => storm(x, s.threat!.houseId));
  }
  if (count(s, 'digester') < 3) {
    const i = organSpot(s, 'digester', [heart]);
    if (i !== null) s = tryAct(s, (x) => growOrgan(x, i, 'digester'));
  }
  if (count(s, 'spore_tower') < 4 && holdings.length) {
    const i = organSpot(s, 'spore_tower', holdings);
    if (i !== null) s = tryAct(s, (x) => growOrgan(x, i, 'spore_tower'));
  }
  // Overgrow holdings with good odds.
  for (const i of holdings) {
    if (canOvergrow(s, i) === null && overgrowOdds(s, i) >= 70) s = tryAct(s, (x) => overgrow(x, i));
  }
  // Spores: pacts, then whispers.
  for (const [id, r] of liveHouses(s)) {
    if (!pactBlocked(r)) s = tryAct(s, (x) => offerPact(x, id));
    else if (!r.absorbed && !r.pact && (r.trust ?? 0) < W.pactTrust && player(s).influence >= W.whisperCost + 4) s = tryAct(s, (x) => whisper(x, id));
  }
  // Grow into open plains next to the forest, a few a year.
  let grown = 0;
  for (let i = 0; i < s.tiles.length && grown < 3 && player(s).credits > 120; i++) {
    if (canGrow(s, i) === null && neighbors(i, s.width, s.height).some((n) => core(s).has(n))) {
      s = tryAct(s, (x) => grow(x, i));
      grown++;
    }
  }
  void BUILDINGS;
  return endWeaveTurn(s);
}

export function playWeave(s: GameState, active: boolean, years = W.years): GameState {
  for (let y = 0; y < years && !s.gameOver; y++) s = active ? weaveYear(s) : endWeaveTurn(s);
  return s;
}
