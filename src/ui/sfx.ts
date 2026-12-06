// Sound effects, synthesized with the Web Audio API: no files to download,
// and they work offline. Also haptics on phones that support them.

const SETTINGS_KEY = 'inheritors.settings';

export interface FeelSettings {
  sound: boolean;
  vibration: boolean;
}

export function loadSettings(): FeelSettings {
  try {
    return { sound: true, vibration: true, ...JSON.parse(localStorage.getItem(SETTINGS_KEY) ?? '{}') };
  } catch {
    return { sound: true, vibration: true };
  }
}

let settings = loadSettings();

export function saveSettings(next: FeelSettings) {
  settings = next;
  try {
    localStorage.setItem(SETTINGS_KEY, JSON.stringify(next));
  } catch {
    // Private mode: settings last for this visit only.
  }
}

export const getSettings = () => settings;

let ac: AudioContext | null = null;
let master: GainNode | null = null;
let noiseBuffer: AudioBuffer | null = null;

function audio(): AudioContext | null {
  if (!settings.sound) return null;
  if (!ac) {
    const Ctor = window.AudioContext ?? (window as unknown as { webkitAudioContext?: typeof AudioContext }).webkitAudioContext;
    if (!Ctor) return null;
    ac = new Ctor();
    master = ac.createGain();
    master.gain.value = 0.45;
    // A gentle compressor keeps stacked sounds from clipping.
    const comp = ac.createDynamicsCompressor();
    master.connect(comp).connect(ac.destination);
    noiseBuffer = ac.createBuffer(1, ac.sampleRate, ac.sampleRate);
    const data = noiseBuffer.getChannelData(0);
    for (let i = 0; i < data.length; i++) data[i] = Math.random() * 2 - 1;
  }
  if (ac.state === 'suspended') void ac.resume();
  return ac;
}

/** Browsers start audio only after a tap: call this from the first gesture. */
export function unlockAudio() {
  audio();
}

interface ToneOpts {
  freq: number;
  to?: number;
  dur: number;
  type?: OscillatorType;
  gain?: number;
  attack?: number;
  at?: number;
  /** Vibrato or FM: modulator frequency and depth in Hz. */
  fm?: [number, number];
}

function tone(o: ToneOpts) {
  const a = audio();
  if (!a || !master) return;
  const t = a.currentTime + (o.at ?? 0);
  const osc = a.createOscillator();
  const g = a.createGain();
  osc.type = o.type ?? 'sine';
  osc.frequency.setValueAtTime(o.freq, t);
  if (o.to) osc.frequency.exponentialRampToValueAtTime(Math.max(1, o.to), t + o.dur);
  if (o.fm) {
    const mod = a.createOscillator();
    const depth = a.createGain();
    mod.frequency.value = o.fm[0];
    depth.gain.value = o.fm[1];
    mod.connect(depth).connect(osc.frequency);
    mod.start(t);
    mod.stop(t + o.dur + 0.05);
  }
  const peak = o.gain ?? 0.3;
  const attack = o.attack ?? 0.005;
  g.gain.setValueAtTime(0.0001, t);
  g.gain.exponentialRampToValueAtTime(peak, t + attack);
  g.gain.exponentialRampToValueAtTime(0.0001, t + o.dur);
  osc.connect(g).connect(master);
  osc.start(t);
  osc.stop(t + o.dur + 0.05);
}

interface NoiseOpts {
  dur: number;
  filter?: BiquadFilterType;
  freq: number;
  to?: number;
  q?: number;
  gain?: number;
  attack?: number;
  at?: number;
}

function noise(o: NoiseOpts) {
  const a = audio();
  if (!a || !master || !noiseBuffer) return;
  const t = a.currentTime + (o.at ?? 0);
  const src = a.createBufferSource();
  src.buffer = noiseBuffer;
  src.loop = true;
  const f = a.createBiquadFilter();
  f.type = o.filter ?? 'lowpass';
  f.frequency.setValueAtTime(o.freq, t);
  if (o.to) f.frequency.exponentialRampToValueAtTime(Math.max(20, o.to), t + o.dur);
  f.Q.value = o.q ?? 1;
  const g = a.createGain();
  const peak = o.gain ?? 0.3;
  g.gain.setValueAtTime(0.0001, t);
  g.gain.exponentialRampToValueAtTime(peak, t + (o.attack ?? 0.005));
  g.gain.exponentialRampToValueAtTime(0.0001, t + o.dur);
  src.connect(f).connect(g).connect(master);
  src.start(t, Math.random() * 0.5);
  src.stop(t + o.dur + 0.05);
}

const SOUNDS = {
  tap: () => tone({ freq: 880, to: 660, dur: 0.05, gain: 0.06 }),
  undo: () => {
    tone({ freq: 740, to: 370, dur: 0.14, type: 'triangle', gain: 0.08 });
    noise({ dur: 0.12, freq: 3000, to: 800, gain: 0.04 });
  },
  choose: () => {
    tone({ freq: 520, dur: 0.08, gain: 0.12, type: 'triangle' });
    tone({ freq: 780, dur: 0.12, gain: 0.08, type: 'triangle', at: 0.05 });
  },
  error: () => {
    tone({ freq: 150, dur: 0.1, gain: 0.12, type: 'square' });
    tone({ freq: 120, dur: 0.14, gain: 0.12, type: 'square', at: 0.12 });
  },
  build: () => {
    tone({ freq: 140, to: 45, dur: 0.28, gain: 0.55 });
    noise({ dur: 0.12, freq: 1800, to: 300, gain: 0.25 });
    tone({ freq: 1320, dur: 0.35, gain: 0.07, type: 'triangle', at: 0.1, fm: [7, 6] });
  },
  upgrade: () => {
    tone({ freq: 330, to: 660, dur: 0.25, gain: 0.15, type: 'triangle' });
    tone({ freq: 990, dur: 0.3, gain: 0.08, type: 'square', at: 0.18 });
    noise({ dur: 0.08, freq: 4000, filter: 'highpass', gain: 0.12, at: 0.18 });
  },
  road: () => noise({ dur: 0.18, freq: 900, to: 200, gain: 0.2 }),
  demolish: () => {
    noise({ dur: 0.6, freq: 2500, to: 120, gain: 0.45 });
    tone({ freq: 90, to: 35, dur: 0.5, gain: 0.5 });
    noise({ dur: 0.2, freq: 600, filter: 'bandpass', q: 3, gain: 0.25, at: 0.15 });
  },
  coins: () => {
    tone({ freq: 1568, dur: 0.12, gain: 0.08, type: 'triangle' });
    tone({ freq: 2093, dur: 0.2, gain: 0.08, type: 'triangle', at: 0.07 });
  },
  turn: () => {
    noise({ dur: 0.9, freq: 200, to: 1400, filter: 'bandpass', q: 0.8, gain: 0.12, attack: 0.4 });
    tone({ freq: 196, dur: 1.2, gain: 0.12, attack: 0.2 });
    tone({ freq: 392, dur: 1.4, gain: 0.07, type: 'triangle', at: 0.5, fm: [5, 3] });
  },
  card: () => {
    tone({ freq: 659, dur: 0.5, gain: 0.08, type: 'triangle' });
    tone({ freq: 988, dur: 0.6, gain: 0.05, type: 'sine', at: 0.08 });
  },
  death: () => {
    for (const [f, g] of [[110, 0.3], [220, 0.12], [331, 0.06]] as const) tone({ freq: f, dur: 2.4, gain: g, attack: 0.01 });
    tone({ freq: 104, dur: 2.2, gain: 0.15, at: 0.9 });
  },
  birth: () => [784, 988, 1175, 1568].forEach((f, k) => tone({ freq: f, dur: 0.35, gain: 0.08, type: 'triangle', at: k * 0.08 })),
  gavel: () => {
    noise({ dur: 0.07, freq: 1200, filter: 'bandpass', q: 4, gain: 0.4 });
    tone({ freq: 220, to: 160, dur: 0.1, gain: 0.25, type: 'triangle' });
    noise({ dur: 0.07, freq: 1200, filter: 'bandpass', q: 4, gain: 0.4, at: 0.2 });
    tone({ freq: 220, to: 160, dur: 0.1, gain: 0.25, type: 'triangle', at: 0.2 });
  },
  war: () => {
    for (const at of [0, 0.25, 0.42]) {
      tone({ freq: 80, to: 40, dur: 0.35, gain: 0.6, at });
      noise({ dur: 0.15, freq: 500, gain: 0.3, at });
    }
    tone({ freq: 233, dur: 0.8, gain: 0.08, type: 'sawtooth', at: 0.5 });
    tone({ freq: 349, dur: 0.8, gain: 0.06, type: 'sawtooth', at: 0.5 });
  },
  recruit: () => {
    tone({ freq: 100, to: 60, dur: 0.18, gain: 0.4 });
    noise({ dur: 0.05, freq: 3000, filter: 'highpass', gain: 0.12, at: 0.02 });
  },
  peace: () => [392, 494, 587].forEach((f) => tone({ freq: f, dur: 1.2, gain: 0.07, type: 'triangle', attack: 0.08 })),
  chop: () => {
    for (const at of [0, 0.16]) noise({ dur: 0.09, freq: 2200, filter: 'bandpass', q: 2, gain: 0.35, at });
    noise({ dur: 0.7, freq: 600, to: 150, gain: 0.2, at: 0.3, attack: 0.1 });
  },
  burn: () => {
    noise({ dur: 1.2, freq: 900, filter: 'bandpass', q: 0.7, gain: 0.25, attack: 0.15 });
    for (let k = 0; k < 9; k++) noise({ dur: 0.03, freq: 3000 + k * 300, filter: 'highpass', gain: 0.18, at: Math.random() * 1 });
    tone({ freq: 60, dur: 1, gain: 0.2, attack: 0.2 });
  },
  grow: () => {
    noise({ dur: 0.9, freq: 300, to: 2000, filter: 'bandpass', q: 1.5, gain: 0.12, attack: 0.3 });
    tone({ freq: 147, to: 220, dur: 0.9, gain: 0.15, attack: 0.25, fm: [3, 4] });
  },
  organ: () => {
    for (let k = 0; k < 5; k++) tone({ freq: 300 + k * 90, to: 500 + k * 120, dur: 0.12, gain: 0.08, at: k * 0.06, fm: [30, 40] });
    tone({ freq: 110, dur: 0.6, gain: 0.2, attack: 0.05 });
  },
  overgrow: () => {
    tone({ freq: 55, to: 40, dur: 1.2, gain: 0.35, type: 'sawtooth', attack: 0.15 });
    noise({ dur: 1, freq: 200, to: 900, gain: 0.3, attack: 0.3 });
    noise({ dur: 0.25, freq: 1500, to: 200, gain: 0.35, at: 0.7 });
  },
  storm: () => {
    noise({ dur: 1.6, freq: 300, to: 3000, filter: 'bandpass', q: 2, gain: 0.3, attack: 0.5 });
    noise({ dur: 1.2, freq: 4000, to: 600, filter: 'bandpass', q: 3, gain: 0.15, at: 0.5 });
  },
  whisper: () => {
    noise({ dur: 1.1, freq: 5000, to: 2500, filter: 'bandpass', q: 6, gain: 0.08, attack: 0.3 });
    [1047, 1319, 1568].forEach((f, k) => tone({ freq: f, dur: 0.9, gain: 0.03, at: 0.15 * k, fm: [6, 8] }));
  },
  heartbeat: () => {
    for (const at of [0, 0.22, 0.9, 1.12]) tone({ freq: 60, to: 40, dur: 0.18, gain: at % 0.9 === 0 ? 0.6 : 0.4, at });
  },
  robot: () => {
    tone({ freq: 440, dur: 0.6, gain: 0.12, type: 'square', fm: [220, 300] });
    tone({ freq: 880, to: 220, dur: 0.5, gain: 0.06, type: 'sawtooth', at: 0.2 });
  },
  goal: () => [523, 659, 784, 1047, 1319].forEach((f, k) => tone({ freq: f, dur: 0.6, gain: 0.1, type: 'triangle', at: k * 0.11 })),
  gameover: () => [220, 196, 165, 131].forEach((f, k) => tone({ freq: f, dur: 1.2, gain: 0.15, type: 'triangle', at: k * 0.35 })),
};

export type SoundId = keyof typeof SOUNDS;

const lastPlayed = new Map<SoundId, number>();

export function play(id: SoundId) {
  if (!settings.sound) return;
  // The same sound twice within 60 ms is one sound.
  const now = performance.now();
  if (now - (lastPlayed.get(id) ?? 0) < 60) return;
  lastPlayed.set(id, now);
  try {
    SOUNDS[id]();
  } catch (err) {
    console.warn('Sound failed', err);
  }
}

export function vibrate(pattern: number | number[]) {
  if (!settings.vibration) return;
  try {
    navigator.vibrate?.(pattern);
  } catch {
    // Not supported: fine.
  }
}
