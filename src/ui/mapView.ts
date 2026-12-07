import { holdings, player } from '../sim/factions';
import type { BuildingId } from '../data/buildings';
import { TIER_LIST } from '../data/tiers';
import { hexAt, hexCenter, inBounds, neighbors, toCoord, toIndex } from '../sim/hex';
import { forecast } from '../sim/forecast';
import { claimsLand } from '../sim/land';
import { knows } from '../sim/deposits';
import { fogged, sightOf, type Sight } from '../sim/fog';
import type { RareId } from '../data/deposits';
import type { BuildingStatus, GameState } from '../sim/state';

const R = 28; // hex radius in world units
const MIN_SCALE = 0.15;
const MAX_SCALE = 2.6;
const TAP_SLOP = 8; // px a pointer can move and still count as a tap

const RARE_COLORS: Record<RareId, string> = {
  crystal: '#9fe3ff',
  helium3: '#c9b6ff',
  rare_earths: '#e8a05a',
  wreck: '#9a9a9a',
};

const COLORS = {
  fog: '#0b0e14',
  fogEdge: '#151a24',
  bg: '#06090d',
  plains: ['#161d24', '#26313b'],
  highlands: ['#1d1f27', '#363a49'],
  dust: ['#272116', '#463b27'],
  marsh: ['#1a1d14', '#383f29'],
  tundra: ['#1b232a', '#3a4853'],
  volcanic: ['#261413', '#55271f'],
  crater: ['#201d1b', '#433d37'],
  rock: ['#2a2420', '#4b4037'],
  ice: ['#16283a', '#3b5d78'],
  forest: ['#0c2624', '#1f5a55'],
  amber: '#ffb347',
  amberDim: 'rgba(255, 179, 71, 0.55)',
  warn: '#ff5a4f',
  select: '#f4f1ea',
  village: '#f29bd0',
  teal: '#3fd0c9',
};

type Problem = 'power' | 'crew' | 'input' | 'paused' | 'other';

/** Sorts a stop reason into the badge that shows it. */
export function problemOf(st: BuildingStatus): Problem {
  if (st.paused) return 'paused';
  const why = st.reason ?? '';
  if (why.includes('power')) return 'power';
  if (why.includes('crew')) return 'crew';
  if (why.startsWith('needs')) return 'input';
  return 'other';
}

const ORGANS = new Set<string>(['heart', 'spore_tower', 'digester', 'den']);

export type BurstKind = 'build' | 'upgrade' | 'demolish' | 'road' | 'grow' | 'organ' | 'clear' | 'burn' | 'overgrow' | 'capture' | 'pulse';

interface Particle {
  x: number;
  y: number;
  vx: number;
  vy: number;
  size: number;
  color: string;
  /** Downward pull, world units per second². */
  gravity: number;
  spin?: number;
  wobble?: number;
}

interface Effect {
  kind: BurstKind | 'text';
  index: number;
  start: number;
  dur: number;
  color: string;
  text?: string;
  particles: Particle[];
}

const REDUCED = typeof matchMedia === 'function' && matchMedia('(prefers-reduced-motion: reduce)').matches;

export interface MapView {
  /** Plays a visual effect on a hex. */
  burst(index: number, kind: BurstKind, color?: string): void;
  /** A number or word that rises from a hex and fades. */
  floatText(index: number, text: string, color?: string): void;
  setState(state: GameState): void;
  setSelected(index: number | null): void;
  centerOn(index: number): void;
  /** Glides the map so a hex sits above the bottom sheet, if the sheet would hide it. */
  reveal(index: number): void;
  zoom(factor: number): void;
  render(): void;
}

export function createMapView(canvas: HTMLCanvasElement, onTap: (index: number | null) => void): MapView {
  const ctx = canvas.getContext('2d')!;
  let state: GameState | null = null;
  let selected: number | null = null;
  const cam = { x: 0, y: 0, scale: 1 };
  let frame = 0;
  let effects: Effect[] = [];
  let glide: { fx: number; fy: number; tx: number; ty: number; start: number } | null = null;

  const rnd = (a: number, b: number) => a + Math.random() * (b - a);
  function particles(n: number, make: (k: number) => Particle): Particle[] {
    return REDUCED ? [] : Array.from({ length: n }, (_, k) => make(k));
  }
  function spray(n: number, colors: string[], speed: [number, number], gravity: number, size: [number, number], up = 0): Particle[] {
    return particles(n, () => {
      const a = rnd(0, Math.PI * 2);
      const v = rnd(speed[0], speed[1]);
      return { x: rnd(-6, 6), y: rnd(-6, 6), vx: Math.cos(a) * v, vy: Math.sin(a) * v - up, size: rnd(size[0], size[1]), color: colors[Math.floor(rnd(0, colors.length))], gravity };
    });
  }

  function makeEffect(index: number, kind: BurstKind, color?: string): Effect {
    const base = { kind, index, start: performance.now(), color: color ?? COLORS.amber };
    switch (kind) {
      case 'build':
        return { ...base, dur: 900, particles: spray(14, ['#8a7a66', '#b59a72', '#5b4d40'], [30, 90], 160, [1.5, 3.5], 40) };
      case 'upgrade':
        return { ...base, dur: 1000, particles: spray(16, [COLORS.amber, '#fff1c9'], [20, 70], -30, [1, 2.2], 30) };
      case 'demolish':
        return {
          ...base,
          dur: 1200,
          particles: [...spray(22, [COLORS.amber, '#5b4d40', '#2a2420', '#8a7a66'], [60, 160], 260, [2, 4.5], 60), ...spray(8, ['rgba(120,120,120,0.5)'], [5, 20], -15, [6, 10])],
        };
      case 'road':
        return { ...base, dur: 600, particles: spray(8, ['#8a7a66', '#5b4d40'], [20, 50], 120, [1.2, 2.5], 20) };
      case 'grow':
        return {
          ...base,
          color: color ?? COLORS.teal,
          dur: 1600,
          particles: particles(16, () => ({ x: rnd(-R * 0.7, R * 0.7), y: rnd(-R * 0.5, R * 0.6), vx: 0, vy: rnd(-28, -12), size: rnd(1.2, 2.6), color: Math.random() < 0.5 ? COLORS.teal : '#b8fff9', gravity: 0, wobble: rnd(4, 9) })),
        };
      case 'organ':
        return { ...base, color: color ?? COLORS.teal, dur: 1400, particles: spray(18, [COLORS.teal, '#b8fff9', '#7ff3ec'], [15, 50], -20, [1.2, 2.8], 10) };
      case 'clear':
        return {
          ...base,
          color: color ?? COLORS.teal,
          dur: 1500,
          particles: particles(12, () => ({ x: rnd(-R * 0.6, R * 0.6), y: rnd(-R * 0.6, 0), vx: rnd(-20, 20), vy: rnd(-30, -5), size: rnd(2.5, 4), color: Math.random() < 0.6 ? '#2f8f88' : COLORS.teal, gravity: 70, spin: rnd(-6, 6) })),
        };
      case 'burn':
        return {
          ...base,
          color: color ?? '#ff7a2f',
          dur: 1800,
          particles: [
            ...particles(24, () => ({ x: rnd(-R * 0.6, R * 0.6), y: rnd(-R * 0.4, R * 0.5), vx: rnd(-10, 10), vy: rnd(-60, -25), size: rnd(1, 2.4), color: Math.random() < 0.5 ? '#ffb347' : '#ff5a2f', gravity: -10, wobble: rnd(3, 8) })),
            ...spray(8, ['rgba(70,70,70,0.45)'], [5, 15], -25, [7, 12]),
          ],
        };
      case 'overgrow':
        return {
          ...base,
          color: color ?? COLORS.teal,
          dur: 1500,
          particles: [...spray(14, ['#5b4d40', '#8a7a66', COLORS.amber], [50, 120], 200, [2, 4], 40), ...spray(14, [COLORS.teal, '#7ff3ec'], [10, 40], -20, [1.2, 2.6])],
        };
      case 'capture':
        return { ...base, dur: 1300, particles: spray(18, [color ?? COLORS.amber, '#ffffff'], [40, 110], 120, [1.5, 3], 50) };
      case 'pulse':
        return { ...base, dur: 900, particles: [] };
    }
  }

  function drawEffects(now: number): boolean {
    if (!state || !effects.length) return false;
    effects = effects.filter((e) => now - e.start < e.dur);
    for (const e of effects) {
      const t = (now - e.start) / e.dur;
      const s = (now - e.start) / 1000;
      const { x, y } = hexCenter(toCoord(e.index, state.width), R);
      ctx.save();
      ctx.translate(x, y);
      const fade = 1 - t;
      if (e.kind === 'text') {
        ctx.globalAlpha = Math.min(1, fade * 1.6);
        ctx.font = `700 ${Math.round(13 / Math.max(0.6, cam.scale))}px system-ui, sans-serif`;
        ctx.textAlign = 'center';
        ctx.lineWidth = 3;
        ctx.strokeStyle = 'rgba(6, 9, 13, 0.85)';
        const ty = -R * 0.6 - (REDUCED ? 0 : 26 * Math.sqrt(t));
        ctx.strokeText(e.text!, 0, ty);
        ctx.fillStyle = e.color;
        ctx.fillText(e.text!, 0, ty);
        ctx.restore();
        continue;
      }
      // A flash of the hex, then rings.
      const flash = Math.max(0, 1 - t * 3);
      if (flash > 0) {
        hexPath(0, 0, R - 1);
        ctx.globalAlpha = flash * (e.kind === 'burn' ? 0.5 : 0.35);
        ctx.fillStyle = e.color;
        ctx.fill();
      }
      ctx.globalAlpha = fade;
      ctx.strokeStyle = e.color;
      ctx.shadowColor = e.color;
      ctx.shadowBlur = 12;
      if (REDUCED) {
        // Reduced motion: the flash alone.
      } else if (e.kind === 'overgrow') {
        // Roots close in.
        ctx.lineWidth = 3;
        ctx.beginPath();
        ctx.arc(0, 0, R * (1.6 - 1.4 * Math.min(1, t * 1.3)), 0, Math.PI * 2);
        ctx.stroke();
      } else if (e.kind !== 'clear' && e.kind !== 'burn') {
        const rings = e.kind === 'upgrade' || e.kind === 'organ' || e.kind === 'pulse' ? 2 : 1;
        for (let k = 0; k < rings; k++) {
          const tk = Math.min(1, Math.max(0, t * 1.4 - k * 0.25));
          if (tk <= 0 || tk >= 1) continue;
          ctx.globalAlpha = 1 - tk;
          ctx.lineWidth = 2.5 * (1 - tk) + 0.5;
          ctx.beginPath();
          ctx.arc(0, 0, R * (0.3 + 1.2 * tk), 0, Math.PI * 2);
          ctx.stroke();
        }
      }
      ctx.shadowBlur = 0;
      for (const p of e.particles) {
        const px = p.x + p.vx * s + (p.wobble ? Math.sin(s * 6 + p.size * 10) * p.wobble : 0);
        const py = p.y + p.vy * s + 0.5 * p.gravity * s * s;
        ctx.globalAlpha = fade;
        ctx.fillStyle = p.color;
        if (p.spin !== undefined) {
          ctx.save();
          ctx.translate(px, py);
          ctx.rotate(p.spin * s);
          ctx.beginPath();
          ctx.ellipse(0, 0, p.size, p.size * 0.45, 0, 0, Math.PI * 2);
          ctx.fill();
          ctx.restore();
        } else {
          ctx.beginPath();
          ctx.arc(px, py, p.size * (p.color.startsWith('rgba') ? 1 + t : 1), 0, Math.PI * 2);
          ctx.fill();
        }
      }
      ctx.restore();
    }
    return effects.length > 0;
  }

  function requestRender() {
    if (!frame) frame = requestAnimationFrame(draw);
  }

  function resize() {
    const dpr = window.devicePixelRatio || 1;
    canvas.width = Math.round(canvas.clientWidth * dpr);
    canvas.height = Math.round(canvas.clientHeight * dpr);
    requestRender();
  }

  const toWorld = (sx: number, sy: number) => ({
    x: (sx - canvas.clientWidth / 2) / cam.scale + cam.x,
    y: (sy - canvas.clientHeight / 2) / cam.scale + cam.y,
  });

  function mapBounds() {
    if (!state) return { w: 0, h: 0 };
    return { w: R * Math.sqrt(3) * (state.width + 0.5), h: R * 1.5 * (state.height - 1) + 2 * R };
  }

  function clampCamera() {
    const { w, h } = mapBounds();
    const ox = -R * Math.sqrt(3) * 0.5;
    const oy = -R;
    cam.x = Math.min(Math.max(cam.x, ox), ox + w);
    cam.y = Math.min(Math.max(cam.y, oy), oy + h);
  }

  function zoomAt(factor: number, sx: number, sy: number) {
    const before = toWorld(sx, sy);
    cam.scale = Math.min(MAX_SCALE, Math.max(MIN_SCALE, cam.scale * factor));
    const after = toWorld(sx, sy);
    cam.x += before.x - after.x;
    cam.y += before.y - after.y;
    clampCamera();
    requestRender();
  }

  function hexPath(cx: number, cy: number, r: number) {
    ctx.beginPath();
    for (let k = 0; k < 6; k++) {
      const a = (Math.PI / 180) * (60 * k - 30);
      const x = cx + r * Math.cos(a);
      const y = cy + r * Math.sin(a);
      if (k === 0) ctx.moveTo(x, y);
      else ctx.lineTo(x, y);
    }
    ctx.closePath();
  }

  // Deterministic per-tile jitter for terrain details.
  const jitter = (i: number, k: number) => {
    const v = Math.sin(i * 12.9898 + k * 78.233) * 43758.5453;
    return v - Math.floor(v);
  };

  function drawTerrain(i: number, cx: number, cy: number) {
    const t = state!.tiles[i].terrain;
    const [fill, stroke] = COLORS[t];
    hexPath(cx, cy, R - 0.8);
    ctx.fillStyle = fill;
    ctx.fill();
    ctx.lineWidth = 1.2;
    ctx.strokeStyle = stroke;
    ctx.stroke();
    // Zoomed far out, colour alone tells the ground apart.
    if (cam.scale < 0.45) return;
    if (t === 'highlands') {
      ctx.strokeStyle = '#4a4f63';
      ctx.lineWidth = 1.6;
      for (let k = 0; k < 2; k++) {
        const x = cx + (jitter(i, k) - 0.5) * R * 1.0;
        const y = cy + (jitter(i, k + 4) - 0.5) * R * 0.9;
        ctx.beginPath();
        ctx.moveTo(x - 6, y + 3);
        ctx.lineTo(x - 2, y - 2);
        ctx.lineTo(x + 1, y + 1);
        ctx.lineTo(x + 6, y - 4);
        ctx.stroke();
      }
    } else if (t === 'dust') {
      ctx.fillStyle = 'rgba(200, 170, 110, 0.22)';
      for (let k = 0; k < 6; k++) {
        ctx.beginPath();
        ctx.arc(cx + (jitter(i, k) - 0.5) * R * 1.2, cy + (jitter(i, k + 6) - 0.5) * R * 1.1, 1.1, 0, Math.PI * 2);
        ctx.fill();
      }
    } else if (t === 'marsh') {
      ctx.strokeStyle = 'rgba(150, 165, 105, 0.45)';
      ctx.lineWidth = 1.3;
      for (let k = 0; k < 3; k++) {
        const x = cx + (jitter(i, k) - 0.5) * R * 1.0;
        const y = cy + (jitter(i, k + 5) - 0.5) * R * 0.8;
        ctx.beginPath();
        ctx.moveTo(x - 5, y);
        ctx.quadraticCurveTo(x - 2.5, y - 2, x, y);
        ctx.quadraticCurveTo(x + 2.5, y + 2, x + 5, y);
        ctx.stroke();
      }
    } else if (t === 'tundra') {
      ctx.strokeStyle = 'rgba(180, 200, 215, 0.25)';
      ctx.lineWidth = 1.2;
      for (let k = 0; k < 3; k++) {
        const x = cx + (jitter(i, k) - 0.5) * R * 1.1;
        const y = cy + (jitter(i, k + 2) - 0.5) * R * 0.9;
        ctx.beginPath();
        ctx.moveTo(x - 2.5, y);
        ctx.lineTo(x + 2.5, y);
        ctx.moveTo(x, y - 2.5);
        ctx.lineTo(x, y + 2.5);
        ctx.stroke();
      }
    } else if (t === 'volcanic') {
      ctx.strokeStyle = 'rgba(255, 110, 60, 0.55)';
      ctx.lineWidth = 1.4;
      const x = cx + (jitter(i, 1) - 0.5) * R * 0.6;
      const y = cy + (jitter(i, 2) - 0.5) * R * 0.5;
      ctx.beginPath();
      ctx.moveTo(x - 8, y - 3);
      ctx.lineTo(x - 2, y + 1);
      ctx.lineTo(x + 3, y - 2);
      ctx.lineTo(x + 8, y + 4);
      ctx.moveTo(x - 2, y + 1);
      ctx.lineTo(x - 1, y + 7);
      ctx.stroke();
    } else if (t === 'crater') {
      ctx.strokeStyle = 'rgba(150, 135, 120, 0.45)';
      ctx.lineWidth = 2;
      ctx.beginPath();
      ctx.ellipse(cx + (jitter(i, 1) - 0.5) * 5, cy + (jitter(i, 2) - 0.5) * 5, R * 0.38, R * 0.3, 0, 0, Math.PI * 2);
      ctx.stroke();
    } else if (t === 'rock') {
      ctx.fillStyle = '#5b4d40';
      for (let k = 0; k < 4; k++) {
        const x = cx + (jitter(i, k) - 0.5) * R * 1.1;
        const y = cy + (jitter(i, k + 9) - 0.5) * R * 1.0;
        ctx.beginPath();
        ctx.moveTo(x - 4, y + 3);
        ctx.lineTo(x, y - 4);
        ctx.lineTo(x + 4, y + 3);
        ctx.closePath();
        ctx.fill();
      }
    } else if (t === 'forest') {
      // Glowing stalks and caps.
      ctx.save();
      ctx.shadowColor = '#3fd0c9';
      ctx.shadowBlur = 6;
      for (let k = 0; k < 3; k++) {
        const x = cx + (jitter(i, k) - 0.5) * R * 1.0;
        const y = cy + (jitter(i, k + 7) - 0.5) * R * 0.8;
        ctx.strokeStyle = 'rgba(63, 208, 201, 0.55)';
        ctx.lineWidth = 1.4;
        ctx.beginPath();
        ctx.moveTo(x, y + 6);
        ctx.lineTo(x, y - 2);
        ctx.stroke();
        ctx.fillStyle = 'rgba(63, 208, 201, 0.75)';
        ctx.beginPath();
        ctx.ellipse(x, y - 3, 4, 2.5, 0, Math.PI, 0);
        ctx.fill();
      }
      ctx.restore();
    } else if (t === 'ice') {
      ctx.strokeStyle = 'rgba(160, 210, 240, 0.35)';
      ctx.lineWidth = 1.5;
      for (let k = 0; k < 2; k++) {
        const x = cx + (jitter(i, k) - 0.5) * R;
        const y = cy + (jitter(i, k + 5) - 0.5) * R * 0.9;
        ctx.beginPath();
        ctx.moveTo(x - 6, y + 2);
        ctx.lineTo(x + 6, y - 2);
        ctx.stroke();
      }
    } else {
      ctx.fillStyle = 'rgba(120, 140, 150, 0.12)';
      for (let k = 0; k < 3; k++) {
        ctx.beginPath();
        ctx.arc(cx + (jitter(i, k) - 0.5) * R, cy + (jitter(i, k + 3) - 0.5) * R, 1.3, 0, Math.PI * 2);
        ctx.fill();
      }
    }
  }

  function drawGlyph(id: BuildingId, cx: number, cy: number, color = COLORS.amber) {
    ctx.save();
    ctx.translate(cx, cy);
    ctx.fillStyle = '#1d150b';
    ctx.strokeStyle = color;
    ctx.lineWidth = 2;
    ctx.shadowColor = color;
    ctx.shadowBlur = 10;
    ctx.beginPath();
    ctx.arc(0, 0, R * 0.62, 0, Math.PI * 2);
    ctx.fill();
    ctx.stroke();
    ctx.shadowBlur = 0;
    ctx.fillStyle = color;
    ctx.strokeStyle = color;
    ctx.beginPath();
    switch (id) {
      case 'generator': // lightning bolt
        ctx.moveTo(2, -11);
        ctx.lineTo(-6, 2);
        ctx.lineTo(0, 2);
        ctx.lineTo(-2, 11);
        ctx.lineTo(6, -2);
        ctx.lineTo(0, -2);
        ctx.closePath();
        ctx.fill();
        break;
      case 'mine': // pickaxe
        ctx.lineWidth = 2.5;
        ctx.lineCap = 'round';
        ctx.moveTo(-7, 9);
        ctx.lineTo(5, -5);
        ctx.moveTo(-6, -6);
        ctx.quadraticCurveTo(4, -12, 10, -2);
        ctx.stroke();
        break;
      case 'smelter': // factory with chimney
        ctx.moveTo(-10, 9);
        ctx.lineTo(-10, -1);
        ctx.lineTo(-4, -5);
        ctx.lineTo(-4, -1);
        ctx.lineTo(2, -5);
        ctx.lineTo(2, -1);
        ctx.lineTo(4, -1);
        ctx.lineTo(4, -10);
        ctx.lineTo(9, -10);
        ctx.lineTo(9, 9);
        ctx.closePath();
        ctx.fill();
        break;
      case 'depot': // crate
        ctx.rect(-8, -8, 16, 16);
        ctx.fill();
        ctx.strokeStyle = '#1d150b';
        ctx.lineWidth = 2;
        ctx.beginPath();
        ctx.moveTo(-8, -8);
        ctx.lineTo(8, 8);
        ctx.moveTo(8, -8);
        ctx.lineTo(-8, 8);
        ctx.stroke();
        break;
      case 'purifier': // water drop
        ctx.moveTo(0, -11);
        ctx.bezierCurveTo(5, -4, 8, 0, 8, 3);
        ctx.arc(0, 3, 8, 0, Math.PI);
        ctx.bezierCurveTo(-8, 0, -5, -4, 0, -11);
        ctx.fill();
        break;
      case 'hydroponics': // sprout
        ctx.lineWidth = 2.5;
        ctx.lineCap = 'round';
        ctx.moveTo(0, 10);
        ctx.lineTo(0, -2);
        ctx.stroke();
        ctx.beginPath();
        ctx.ellipse(-5, -4, 6, 3, -0.6, 0, Math.PI * 2);
        ctx.ellipse(5, -6, 6, 3, 0.6, 0, Math.PI * 2);
        ctx.fill();
        break;
      case 'fabricator': // gear
        for (let k = 0; k < 8; k++) {
          const a = (k * Math.PI) / 4;
          ctx.save();
          ctx.rotate(a);
          ctx.fillRect(-2.5, -11, 5, 5);
          ctx.restore();
        }
        ctx.arc(0, 0, 7.5, 0, Math.PI * 2);
        ctx.fill();
        ctx.fillStyle = '#1d150b';
        ctx.beginPath();
        ctx.arc(0, 0, 3, 0, Math.PI * 2);
        ctx.fill();
        break;
      case 'hall': // banner on a pole
        ctx.lineWidth = 2;
        ctx.moveTo(-6, 11);
        ctx.lineTo(-6, -11);
        ctx.stroke();
        ctx.beginPath();
        ctx.moveTo(-5, -10);
        ctx.lineTo(9, -10);
        ctx.lineTo(5, -4);
        ctx.lineTo(9, 2);
        ctx.lineTo(-5, 2);
        ctx.closePath();
        ctx.fill();
        break;
      case 'heart': // a glowing core in rings
        ctx.arc(0, 0, 5, 0, Math.PI * 2);
        ctx.fill();
        ctx.beginPath();
        ctx.lineWidth = 1.5;
        ctx.arc(0, 0, 9, 0, Math.PI * 2);
        ctx.stroke();
        break;
      case 'spore_tower': // a tall stalk shedding spores
        ctx.lineWidth = 2.5;
        ctx.lineCap = 'round';
        ctx.moveTo(0, 11);
        ctx.lineTo(0, -6);
        ctx.stroke();
        for (const [dx, dy] of [[-6, -8], [6, -9], [-3, -12], [4, -3], [-5, -2]]) {
          ctx.beginPath();
          ctx.arc(dx, dy, 1.6, 0, Math.PI * 2);
          ctx.fill();
        }
        break;
      case 'digester': // curled stalks
        ctx.lineWidth = 2;
        ctx.lineCap = 'round';
        for (const dx of [-6, 0, 6]) {
          ctx.moveTo(dx, 10);
          ctx.quadraticCurveTo(dx + 5, 0, dx, -6);
        }
        ctx.stroke();
        break;
      case 'den': // a maw with fangs
        ctx.arc(0, 2, 9, Math.PI, 0);
        ctx.closePath();
        ctx.stroke();
        ctx.beginPath();
        for (const dx of [-5, 0, 5]) {
          ctx.moveTo(dx - 2, 2);
          ctx.lineTo(dx, 8);
          ctx.lineTo(dx + 2, 2);
        }
        ctx.fill();
        break;
      case 'outpost': // a beacon mast sending signals
        ctx.lineWidth = 2.2;
        ctx.lineCap = 'round';
        ctx.moveTo(-5, 11);
        ctx.lineTo(0, -4);
        ctx.lineTo(5, 11);
        ctx.moveTo(-3, 5);
        ctx.lineTo(3, 5);
        ctx.stroke();
        ctx.beginPath();
        ctx.arc(0, -6, 2.4, 0, Math.PI * 2);
        ctx.fill();
        ctx.beginPath();
        ctx.arc(0, -6, 6.5, -Math.PI * 0.8, -Math.PI * 0.2);
        ctx.stroke();
        ctx.beginPath();
        ctx.arc(0, -6, 10.5, -Math.PI * 0.75, -Math.PI * 0.25);
        ctx.stroke();
        break;
      case 'habitat': // dome
        ctx.arc(0, 6, 10, Math.PI, 0);
        ctx.closePath();
        ctx.fill();
        ctx.fillStyle = '#1d150b';
        ctx.fillRect(-2.5, 0, 5, 6);
        break;
    }
    ctx.restore();
  }

  /** A badge on a building that will stop this season, showing what it lacks. */
  function drawDeposit(rare: RareId, cx: number, cy: number) {
    ctx.lineWidth = 1.2;
    ctx.strokeStyle = '#0b0d12';
    ctx.fillStyle = RARE_COLORS[rare];
    ctx.beginPath();
    if (rare === 'wreck') {
      // A broken hull: a slanted wedge with a gap.
      ctx.moveTo(cx - 5, cy + 2);
      ctx.lineTo(cx + 1, cy - 3);
      ctx.lineTo(cx + 5, cy - 1);
      ctx.lineTo(cx - 1, cy + 4);
      ctx.closePath();
    } else {
      // A cut gem.
      ctx.moveTo(cx, cy - 5);
      ctx.lineTo(cx + 4, cy - 1);
      ctx.lineTo(cx, cy + 5);
      ctx.lineTo(cx - 4, cy - 1);
      ctx.closePath();
    }
    ctx.fill();
    ctx.stroke();
  }

  function drawWarning(cx: number, cy: number, kind: Problem) {
    const x = cx + R * 0.48;
    const y = cy - R * 0.48;
    ctx.fillStyle = kind === 'paused' ? '#5d6875' : COLORS.warn;
    ctx.beginPath();
    ctx.arc(x, y, 8, 0, Math.PI * 2);
    ctx.fill();
    ctx.fillStyle = '#fff';
    ctx.strokeStyle = '#fff';
    switch (kind) {
      case 'power':
        ctx.beginPath();
        ctx.moveTo(x + 1.5, y - 6);
        ctx.lineTo(x - 3.5, y + 1);
        ctx.lineTo(x - 0.2, y + 1);
        ctx.lineTo(x - 1.5, y + 6);
        ctx.lineTo(x + 3.5, y - 1);
        ctx.lineTo(x + 0.2, y - 1);
        ctx.closePath();
        ctx.fill();
        break;
      case 'crew':
        ctx.beginPath();
        ctx.arc(x, y - 2.6, 2.4, 0, Math.PI * 2);
        ctx.fill();
        ctx.beginPath();
        ctx.arc(x, y + 5.5, 4.4, Math.PI, 0);
        ctx.fill();
        break;
      case 'input':
        ctx.lineWidth = 1.6;
        ctx.strokeRect(x - 3.5, y - 3, 7, 6.5);
        ctx.beginPath();
        ctx.moveTo(x - 3.5, y - 0.5);
        ctx.lineTo(x + 3.5, y - 0.5);
        ctx.stroke();
        break;
      case 'paused':
        ctx.fillRect(x - 3.2, y - 4, 2.2, 8);
        ctx.fillRect(x + 1, y - 4, 2.2, 8);
        break;
      default:
        ctx.fillRect(x - 1.2, y - 5, 2.4, 6);
        ctx.fillRect(x - 1.2, y + 2.5, 2.4, 2.4);
    }
  }

  function draw() {
    frame = 0;
    if (glide) {
      const t = Math.min(1, (performance.now() - glide.start) / 280);
      const e = 1 - Math.pow(1 - t, 3);
      cam.x = glide.fx + (glide.tx - glide.fx) * e;
      cam.y = glide.fy + (glide.ty - glide.fy) * e;
      if (t >= 1) glide = null;
      else requestRender();
    }
    const dpr = window.devicePixelRatio || 1;
    ctx.setTransform(1, 0, 0, 1, 0, 0);
    ctx.fillStyle = COLORS.bg;
    ctx.fillRect(0, 0, canvas.width, canvas.height);
    if (!state) return;
    // The world as the player knows it: out of sight is as last seen, never seen is blank.
    const real = state;
    const s = fogged(real);
    const sight = (i: number): Sight => sightOf(real, i, real.playerId);
    ctx.setTransform(
      dpr * cam.scale,
      0,
      0,
      dpr * cam.scale,
      dpr * (canvas.clientWidth / 2 - cam.x * cam.scale),
      dpr * (canvas.clientHeight / 2 - cam.y * cam.scale),
    );
    const center = (i: number) => hexCenter(toCoord(i, s.width), R);
    // Only hexes on screen are drawn: the planet is far bigger than a phone.
    const view = {
      x0: cam.x - canvas.clientWidth / 2 / cam.scale - R,
      x1: cam.x + canvas.clientWidth / 2 / cam.scale + R,
      y0: cam.y - canvas.clientHeight / 2 / cam.scale - R,
      y1: cam.y + canvas.clientHeight / 2 / cam.scale + R,
    };
    const onScreen = (x: number, y: number) => x >= view.x0 && x <= view.x1 && y >= view.y0 && y <= view.y1;

    for (let i = 0; i < s.tiles.length; i++) {
      const { x, y } = center(i);
      if (onScreen(x, y) && sight(i) !== 'unknown') drawTerrain(i, x, y);
    }

    // Land: each house's claims, tinted and outlined in its colour.
    for (let i = 0; i < s.tiles.length; i++) {
      const o = s.tiles[i].owner;
      if (!o || !claimsLand(s, o)) continue;
      const color = o === s.playerId ? COLORS.amber : s.factions[o].color;
      const { x, y } = center(i);
      if (!onScreen(x, y)) continue;
      hexPath(x, y, R);
      ctx.fillStyle = color;
      ctx.globalAlpha = 0.07;
      ctx.fill();
      // Edge k (between corners k and k + 1) faces 60k degrees; outline the edges facing other land.
      const inside = new Set<number>();
      for (const n of neighbors(i, s.width, s.height)) {
        if (s.tiles[n].owner !== o) continue;
        const c = center(n);
        inside.add((((Math.round(Math.atan2(c.y - y, c.x - x) / (Math.PI / 3)) % 6) + 6) % 6));
      }
      const corner = (k: number) => {
        const a = (Math.PI / 180) * (60 * k - 30);
        return { x: x + (R - 2) * Math.cos(a), y: y + (R - 2) * Math.sin(a) };
      };
      ctx.beginPath();
      for (let k = 0; k < 6; k++) {
        if (inside.has(k)) continue;
        const [p, q] = [corner(k), corner(k + 1)];
        ctx.moveTo(p.x, p.y);
        ctx.lineTo(q.x, q.y);
      }
      ctx.strokeStyle = color;
      ctx.globalAlpha = 0.7;
      ctx.lineWidth = 2;
      ctx.lineCap = 'round';
      ctx.stroke();
      ctx.globalAlpha = 1;
    }

    // Ground the player has surveyed: rich ground as three small ticks, a rare find as a gem (or a hull for a wreck).
    for (let i = 0; i < s.tiles.length; i++) {
      const t = s.tiles[i];
      if (!t.rich && !t.rare) continue;
      if (!knows(s, i, s.playerId)) continue;
      const { x, y } = center(i);
      if (!onScreen(x, y)) continue;
      if (t.rich) {
        ctx.strokeStyle = t.rich === 'rich' ? '#e9c46a' : '#7a6a5a';
        ctx.lineWidth = 1.4;
        ctx.globalAlpha = 0.9;
        ctx.beginPath();
        for (let k = -1; k <= 1; k++) {
          const bx = x + k * 4;
          const by = y + R * 0.62;
          if (t.rich === 'rich') {
            ctx.moveTo(bx - 1.5, by + 1.5);
            ctx.lineTo(bx, by - 1.5);
            ctx.lineTo(bx + 1.5, by + 1.5);
          } else {
            ctx.moveTo(bx - 1.5, by - 1);
            ctx.lineTo(bx, by + 1.5);
            ctx.lineTo(bx + 1.5, by - 1);
          }
        }
        ctx.stroke();
        ctx.globalAlpha = 1;
      }
      if (t.rare) drawDeposit(t.rare, x + R * 0.48, y - R * 0.45);
    }

    // Links: roads and buildings joined to their linked neighbours. Rail is
    // drawn as a bright line with sleepers; links between touching buildings are faint.
    ctx.lineCap = 'round';
    const linked = (i: number) => s.tiles[i].road !== null || s.tiles[i].building !== null;
    const isRail = (i: number) => s.tiles[i].road === 'rail';
    for (let i = 0; i < s.tiles.length; i++) {
      if (!linked(i)) continue;
      const a = center(i);
      for (const n of neighbors(i, s.width, s.height)) {
        if (n < i || !linked(n) || s.tiles[n].owner !== s.tiles[i].owner) continue;
        const b = center(n);
        const own = s.tiles[i].owner === s.playerId;
        const rail = (isRail(i) || isRail(n)) && !(s.tiles[i].road === 'road' || s.tiles[n].road === 'road');
        const touching = s.tiles[i].building !== null && s.tiles[n].building !== null;
        ctx.strokeStyle = own ? (rail ? COLORS.amber : COLORS.amberDim) : (s.factions[s.tiles[i].owner ?? '']?.color ?? '#888');
        ctx.globalAlpha = own ? 1 : 0.45;
        ctx.lineWidth = rail ? 3 : touching ? 3 : 4;
        ctx.beginPath();
        ctx.moveTo(a.x, a.y);
        ctx.lineTo(b.x, b.y);
        ctx.stroke();
        if (rail) {
          // Sleepers across the track.
          const dx = b.x - a.x;
          const dy = b.y - a.y;
          const len = Math.hypot(dx, dy);
          const px = (-dy / len) * 5;
          const py = (dx / len) * 5;
          ctx.lineWidth = 1.5;
          for (let t = 0.2; t < 1; t += 0.2) {
            const x = a.x + dx * t;
            const y = a.y + dy * t;
            ctx.beginPath();
            ctx.moveTo(x - px, y - py);
            ctx.lineTo(x + px, y + py);
            ctx.stroke();
          }
        }
        ctx.globalAlpha = 1;
      }
      if (s.tiles[i].road) {
        const own = s.tiles[i].owner === s.playerId;
        ctx.fillStyle = own ? (isRail(i) ? COLORS.amber : COLORS.amberDim) : (s.factions[s.tiles[i].owner ?? '']?.color ?? '#888');
        ctx.beginPath();
        ctx.arc(a.x, a.y, 4, 0, Math.PI * 2);
        ctx.fill();
      }
    }

    // Landing site glow (not when playing the Weave: the newcomers' landing is not yours).
    const weave = player(s).kind === 'weave';
    if (!weave) {
      const land = center(player(s).capital);
      hexPath(land.x, land.y, R - 3);
      ctx.strokeStyle = 'rgba(255, 179, 71, 0.35)';
      ctx.lineWidth = 3;
      ctx.stroke();
    }
    // Lobes that broke away: dimmed.
    for (const i of s.wild ?? []) {
      const { x, y } = center(i);
      hexPath(x, y, R - 0.8);
      ctx.fillStyle = 'rgba(6, 9, 13, 0.55)';
      ctx.fill();
    }

    // Problems show as soon as they exist: the forecast of the coming season.
    const live = player(s).kind === 'weave' ? null : forecast(real).status;
    for (let i = 0; i < s.tiles.length; i++) {
      const b = s.tiles[i].building;
      if (!b || s.tiles[i].owner !== s.playerId) continue;
      const { x, y } = center(i);
      if (s.tiles[i].paused) ctx.globalAlpha = 0.4;
      drawGlyph(b, x, y, ORGANS.has(b) ? COLORS.teal : COLORS.amber);
      ctx.globalAlpha = 1;
      const level = TIER_LIST.findIndex((t) => t.id === s.tiles[i].tier);
      for (let k = 0; k < level; k++) {
        ctx.fillStyle = COLORS.amber;
        ctx.beginPath();
        ctx.arc(x - (level - 1) * 4 + k * 8, y + R * 0.78, 2.6, 0, Math.PI * 2);
        ctx.fill();
      }
      const st = live?.[i];
      if (st && !st.running) drawWarning(x, y, problemOf(st));
    }

    // The Weave's organs, owned by no house.
    for (let i = 0; i < s.tiles.length; i++) {
      const b = s.tiles[i].building;
      if (!b || s.tiles[i].owner || !ORGANS.has(b)) continue;
      const { x, y } = center(i);
      drawGlyph(b, x, y, COLORS.teal);
    }

    // Rival holdings, in each house's colours.
    for (const f of Object.values(s.factions)) {
      if (f.id === s.playerId) continue;
      const color = f.color;
      for (const hold of holdings(s, f.id)) {
        const { x, y } = center(hold.index);
        hexPath(x, y, R - 3);
        ctx.strokeStyle = color;
        ctx.globalAlpha = 0.6;
        ctx.lineWidth = 2;
        ctx.stroke();
        ctx.globalAlpha = 1;
        drawGlyph(hold.kind, x, y, color);
      }
    }

    // The heart of the Weave, once found.
    const m = s.mystery;
    if (m && m.heart !== null && m.chapter >= 3 && !m.ending && !weave) {
      const { x, y } = center(m.heart);
      ctx.save();
      ctx.shadowColor = '#3fd0c9';
      ctx.shadowBlur = 16;
      ctx.strokeStyle = '#7ff3ec';
      ctx.lineWidth = 2;
      for (const r of [R * 0.35, R * 0.6]) {
        ctx.beginPath();
        ctx.arc(x, y, r, 0, Math.PI * 2);
        ctx.stroke();
      }
      ctx.restore();
    }

    // Native villages: domed huts, ringed when under your protection.
    for (const clan of s.clans ?? []) {
      if (clan.gone) continue;
      const { x, y } = center(clan.village);
      ctx.save();
      ctx.translate(x, y);
      if (clan.protected) {
        hexPath(0, 0, R - 3);
        ctx.setLineDash([3, 3]);
        ctx.strokeStyle = COLORS.village;
        ctx.lineWidth = 1.5;
        ctx.stroke();
        ctx.setLineDash([]);
      }
      ctx.fillStyle = '#1a1424';
      ctx.strokeStyle = COLORS.village;
      ctx.lineWidth = 1.6;
      ctx.shadowColor = COLORS.village;
      ctx.shadowBlur = 8;
      for (const [dx, dy, r] of [[-7, 4, 6], [6, 4, 6], [0, -4, 7]] as const) {
        ctx.beginPath();
        ctx.arc(dx, dy, r, Math.PI, 0);
        ctx.closePath();
        ctx.fill();
        ctx.stroke();
      }
      ctx.restore();
    }

    // Fog: what you remember is dimmed, what you have never seen is dark.
    for (let i = 0; i < s.tiles.length; i++) {
      const v = sight(i);
      if (v === 'visible') continue;
      const { x, y } = center(i);
      if (!onScreen(x, y)) continue;
      hexPath(x, y, R - 0.8);
      ctx.fillStyle = v === 'remembered' ? 'rgba(6, 9, 13, 0.5)' : COLORS.fog;
      ctx.fill();
      if (v === 'unknown') {
        ctx.lineWidth = 1;
        ctx.strokeStyle = COLORS.fogEdge;
        ctx.stroke();
      }
    }

    // Your army at its siege: crossed swords over the hex.
    const siegeAt = player(s).army.target;
    if (siegeAt !== null) {
      const { x, y } = center(siegeAt);
      ctx.save();
      ctx.translate(x + R * 0.5, y - R * 0.55);
      ctx.fillStyle = '#1d150b';
      ctx.strokeStyle = COLORS.amber;
      ctx.lineWidth = 2;
      ctx.beginPath();
      ctx.arc(0, 0, 9, 0, Math.PI * 2);
      ctx.fill();
      ctx.stroke();
      ctx.lineCap = 'round';
      ctx.beginPath();
      ctx.moveTo(-5, -5);
      ctx.lineTo(5, 5);
      ctx.moveTo(5, -5);
      ctx.lineTo(-5, 5);
      ctx.stroke();
      ctx.restore();
    }

    if (selected !== null) {
      const { x, y } = center(selected);
      hexPath(x, y, R - 1.5);
      ctx.strokeStyle = COLORS.select;
      ctx.lineWidth = 3;
      ctx.stroke();
    }

    // Effects animate only while they last; then the map goes still again.
    if (drawEffects(performance.now())) requestRender();
  }

  // Pointer input: drag to pan, pinch or wheel to zoom, tap to select.
  const pointers = new Map<number, { x: number; y: number }>();
  let downAt: { x: number; y: number } | null = null;
  let moved = false;
  let pinchDist = 0;

  const local = (e: PointerEvent | WheelEvent) => {
    const r = canvas.getBoundingClientRect();
    return { x: e.clientX - r.left, y: e.clientY - r.top };
  };

  canvas.addEventListener('pointerdown', (e) => {
    glide = null;
    canvas.setPointerCapture(e.pointerId);
    const p = local(e);
    pointers.set(e.pointerId, p);
    if (pointers.size === 1) {
      downAt = p;
      moved = false;
    } else if (pointers.size === 2) {
      const [a, b] = [...pointers.values()];
      pinchDist = Math.hypot(a.x - b.x, a.y - b.y);
      moved = true;
    }
  });

  canvas.addEventListener('pointermove', (e) => {
    const prev = pointers.get(e.pointerId);
    if (!prev) return;
    const p = local(e);
    if (pointers.size === 1) {
      if (!moved && downAt && Math.hypot(p.x - downAt.x, p.y - downAt.y) > TAP_SLOP) moved = true;
      if (moved) {
        cam.x -= (p.x - prev.x) / cam.scale;
        cam.y -= (p.y - prev.y) / cam.scale;
        clampCamera();
        requestRender();
      }
    }
    pointers.set(e.pointerId, p);
    if (pointers.size === 2) {
      const [a, b] = [...pointers.values()];
      const d = Math.hypot(a.x - b.x, a.y - b.y);
      if (pinchDist > 0) zoomAt(d / pinchDist, (a.x + b.x) / 2, (a.y + b.y) / 2);
      pinchDist = d;
    }
  });

  const end = (e: PointerEvent) => {
    if (!pointers.has(e.pointerId)) return;
    const p = local(e);
    pointers.delete(e.pointerId);
    if (pointers.size === 0 && !moved && e.type === 'pointerup' && state) {
      const w = toWorld(p.x, p.y);
      const c = hexAt(w.x, w.y, R);
      onTap(inBounds(c, state.width, state.height) ? toIndex(c, state.width) : null);
    }
    if (pointers.size < 2) pinchDist = 0;
  };
  canvas.addEventListener('pointerup', end);
  canvas.addEventListener('pointercancel', end);

  canvas.addEventListener(
    'wheel',
    (e) => {
      e.preventDefault();
      const p = local(e);
      zoomAt(Math.exp(-e.deltaY * 0.0015), p.x, p.y);
    },
    { passive: false },
  );

  new ResizeObserver(resize).observe(canvas);

  return {
    burst(index, kind, color) {
      effects.push(makeEffect(index, kind, color));
      requestRender();
    },
    floatText(index, text, color = COLORS.amber) {
      effects.push({ kind: 'text', index, start: performance.now(), dur: 1400, color, text, particles: [] });
      requestRender();
    },
    setState(s) {
      state = s;
      requestRender();
    },
    setSelected(i) {
      selected = i;
      requestRender();
    },
    centerOn(i) {
      if (!state) return;
      const c = hexCenter(toCoord(i, state.width), R);
      cam.x = c.x;
      cam.y = c.y;
      clampCamera();
      requestRender();
    },
    reveal(i) {
      if (!state) return;
      const c = hexCenter(toCoord(i, state.width), R);
      const h = canvas.clientHeight;
      const sy = h / 2 + (c.y - cam.y) * cam.scale;
      // The sheet covers the lower part of the screen; keep the hex in the top third.
      if (sy > 70 && sy < h * 0.34) return;
      const ty = c.y - (h * 0.24 - h / 2) / cam.scale;
      const before = { x: cam.x, y: cam.y };
      cam.y = ty;
      cam.x = Math.abs((c.x - cam.x) * cam.scale) > canvas.clientWidth * 0.4 ? c.x : cam.x;
      clampCamera();
      const to = { x: cam.x, y: cam.y };
      cam.x = before.x;
      cam.y = before.y;
      if (REDUCED) {
        cam.x = to.x;
        cam.y = to.y;
      } else glide = { fx: before.x, fy: before.y, tx: to.x, ty: to.y, start: performance.now() };
      requestRender();
    },
    zoom(f) {
      zoomAt(f, canvas.clientWidth / 2, canvas.clientHeight / 2);
    },
    render: requestRender,
  };
}
