// Small seeded PRNG (mulberry32). The same seed always gives the same sequence.

/** One step: returns a number in [0, 1) and the next state. */
export function rngNext(state: number): [number, number] {
  const a = (state + 0x6d2b79f5) >>> 0;
  let t = a;
  t = Math.imul(t ^ (t >>> 15), t | 1);
  t ^= t + Math.imul(t ^ (t >>> 7), t | 61);
  return [((t ^ (t >>> 14)) >>> 0) / 4294967296, a];
}

export function createRng(seed: number): () => number {
  let state = seed >>> 0;
  return () => {
    const [value, next] = rngNext(state);
    state = next;
    return value;
  };
}

export function randomSeed(): number {
  return Math.floor(Math.random() * 0xffffffff) >>> 0;
}

/** A generator that draws from, and advances, a state's stored RNG. */
export function stateRand(state: { rngState: number }): () => number {
  return () => {
    const [value, next] = rngNext(state.rngState);
    state.rngState = next;
    return value;
  };
}
