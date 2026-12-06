import type { Amounts } from '../data/buildings';
import { RESOURCES, RESOURCE_IDS } from '../data/resources';

export function amounts(a: Amounts, empty = 'nothing'): string {
  const parts = RESOURCE_IDS.filter((r) => a[r]).map((r) => `${a[r]} ${RESOURCES[r].name.toLowerCase()}`);
  return parts.length ? parts.join(', ') : empty;
}

export function signed(n: number): string {
  return n > 0 ? `+${n}` : n < 0 ? `−${-n}` : '0';
}

export function plural(n: number, word: string, many = `${word}s`): string {
  return `${n} ${n === 1 ? word : many}`;
}
