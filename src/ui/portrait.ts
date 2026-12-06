// Layered portraits drawn from a character's genes: face, skin, hair, eyes.
// Age greys the hair and lines the face. Uploaded minds are wireframe holograms.

import { ageOf, playerHouseId } from '../sim/family';
import type { Character, GameState } from '../sim/state';

const SKIN = ['#f1d3bc', '#e0b48f', '#c68e63', '#a26a43', '#7a4b2c', '#563321'];
const HAIR = ['#1d1712', '#3b2416', '#6b4226', '#a8723c', '#d6b06a', '#8c2f1c', '#2c3e57'];
const HOUSE_COLOR: Record<string, string> = {
  okafor: '#3e7d5a',
  lindqvist: '#4f6fa8',
  sato: '#a8484f',
  demir: '#7d5aa8',
  colony: '#5d6670',
};

function mix(a: string, b: string, t: number): string {
  const p = (s: string) => [1, 3, 5].map((i) => parseInt(s.slice(i, i + 2), 16));
  const [x, y] = [p(a), p(b)];
  return `#${x.map((v, i) => Math.round(v + (y[i] - v) * t).toString(16).padStart(2, '0')).join('')}`;
}

/** Head outlines, by the face gene. */
const FACES = [
  'M30 44 Q30 18 50 18 Q70 18 70 44 Q70 70 50 74 Q30 70 30 44Z', // oval
  'M28 45 Q28 19 50 19 Q72 19 72 45 Q72 68 50 71 Q28 68 28 45Z', // round
  'M32 42 Q32 16 50 16 Q68 16 68 42 Q68 72 50 76 Q32 72 32 42Z', // long
  'M30 40 Q30 18 50 18 Q70 18 70 40 L69 60 Q64 72 50 73 Q36 72 31 60Z', // square
];

function eyes(kind: number, ink: string): string {
  switch (kind) {
    case 0:
      return `<circle cx="41" cy="44" r="2.6" fill="${ink}"/><circle cx="59" cy="44" r="2.6" fill="${ink}"/>`;
    case 1:
      return `<ellipse cx="41" cy="44" rx="3.6" ry="2" fill="${ink}"/><ellipse cx="59" cy="44" rx="3.6" ry="2" fill="${ink}"/>`;
    case 2:
      return `<path d="M37 44 h8 M55 44 h8" stroke="${ink}" stroke-width="2.2" stroke-linecap="round"/>`;
    default:
      return `<path d="M37 45 Q41 41 45 45 Q41 47 37 45Z M55 45 Q59 41 63 45 Q59 47 55 45Z" fill="${ink}"/>`;
  }
}

/** Hair behind the head (long styles) and in front of it. */
function hair(style: number, sex: 'f' | 'm', color: string): { back: string; front: string } {
  const f = (d: string) => `<path d="${d}" fill="${color}"/>`;
  switch (style) {
    case 0: // short crop
      return { back: '', front: f('M29 40 Q28 14 50 13 Q72 14 71 40 Q66 26 50 25 Q34 26 29 40Z') };
    case 1: // side part
      return { back: '', front: f('M28 44 Q26 12 52 12 Q74 14 72 42 Q70 28 60 24 Q46 30 32 30 Q29 36 28 44Z') };
    case 2: // close shave
      return { back: '', front: `<path d="M31 36 Q32 17 50 17 Q68 17 69 36 Q60 24 50 24 Q40 24 31 36Z" fill="${color}" opacity="0.65"/>` };
    case 3: // long
      return {
        back: f(sex === 'f' ? 'M25 44 Q22 12 50 11 Q78 12 75 44 L77 84 L23 84Z' : 'M26 44 Q24 13 50 12 Q76 13 74 44 L74 66 L26 66Z'),
        front: f('M28 42 Q28 13 50 13 Q72 13 72 42 Q66 24 50 23 Q34 24 28 42Z'),
      };
    default: // tied up
      return {
        back: `<circle cx="50" cy="12" r="8" fill="${color}"/>`,
        front: f('M29 40 Q29 15 50 15 Q71 15 71 40 Q64 24 50 23 Q36 24 29 40Z'),
      };
  }
}

/** An SVG portrait of the character as they are at `turn` (or at death). */
export function portraitSvg(state: GameState, c: Character): string {
  const age = ageOf(c, c.died ?? state.turn);
  const g = c.genes;
  const holo = c.fate === 'uploaded';
  // The undying: a metal version of their old face.
  const metal = c.fate === 'robot';
  const skin = holo ? 'none' : metal ? '#8794a1' : SKIN[g.skin % SKIN.length];
  const grey = age >= 70 ? 0.85 : age >= 55 ? 0.45 : 0;
  const hairColor = holo ? 'none' : metal ? '#55606b' : mix(HAIR[g.hair % HAIR.length], '#cfcfcf', grey);
  const cloth = holo ? 'none' : c.house === playerHouseId(state) ? '#a8732f' : (HOUSE_COLOR[c.house] ?? '#5d6670');
  const ink = holo ? '#3fd0c9' : metal ? '#ffb347' : '#1a1410';
  const stroke = holo ? ' stroke="#3fd0c9" stroke-width="1.4"' : '';
  const { back, front } = hair(g.style % 5, c.sex, hairColor);
  const lines = metal
    ? '<path d="M50 24 V44 M33 50 h6 M61 50 h6" stroke="#5b6670" stroke-width="1" fill="none"/>'
    : age >= 45
      ? `<path d="M36 52 q2 3 0 6 M64 52 q-2 3 0 6${age >= 65 ? ' M40 31 h20' : ''}" stroke="${holo ? '#3fd0c9' : 'rgba(0,0,0,0.25)'}" stroke-width="1" fill="none"/>`
      : '';
  // Children are drawn smaller, lower in the frame.
  const scale = age < 16 ? 0.72 + age * 0.0175 : 1;
  const shift = (1 - scale) * 50;
  const strokeAll = (svg: string) => (holo ? svg.replace(/<(path|circle|ellipse|rect)/g, `<$1${stroke} fill-opacity="0"`) : svg);
  const body = strokeAll(
    `${back}<path d="M12 100 Q16 78 50 76 Q84 78 88 100Z" fill="${cloth}"/>` +
      `<rect x="44" y="64" width="12" height="14" fill="${skin}"/>` +
      `<path d="${FACES[g.face % FACES.length]}" fill="${skin}"/>` +
      front,
  );
  const face = `${eyes(g.eyes % 4, ink)}<path d="M44 60 Q50 63 56 60" stroke="${ink}" stroke-width="1.6" fill="none" stroke-linecap="round"/>${lines}`;
  const scan = holo
    ? '<g opacity="0.25">' + Array.from({ length: 12 }, (_, k) => `<rect x="0" y="${k * 8 + 2}" width="100" height="1.2" fill="#3fd0c9"/>`).join('') + '</g>'
    : '';
  return (
    `<svg viewBox="0 0 100 100" aria-hidden="true">` +
    `<g><rect width="100" height="100" fill="${holo ? '#071a1c' : '#151d26'}"/>` +
    `<g transform="translate(${shift} ${shift * 1.6}) scale(${scale})">${body}${face}</g>${scan}</g></svg>`
  );
}

export function portrait(state: GameState, c: Character, size = 56): HTMLElement {
  const el = document.createElement('span');
  el.className = `portrait${c.fate === 'uploaded' ? ' holo' : c.fate === 'robot' && c.died === null ? ' robot' : c.died !== null ? ' gone' : ''}`;
  el.style.width = el.style.height = `${size}px`;
  el.innerHTML = portraitSvg(state, c);
  return el;
}
