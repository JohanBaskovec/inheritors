import type { GameState } from '../sim/state';
import { migrate } from './migrate';

const DB_NAME = 'inheritors';
const STORE = 'saves';
const AUTOSAVE_KEY = 'autosave';

function openDb(): Promise<IDBDatabase> {
  return new Promise((resolve, reject) => {
    const req = indexedDB.open(DB_NAME, 1);
    req.onupgradeneeded = () => req.result.createObjectStore(STORE);
    req.onsuccess = () => resolve(req.result);
    req.onerror = () => reject(req.error);
  });
}

let dbPromise: Promise<IDBDatabase> | null = null;
const db = () => (dbPromise ??= openDb());

export async function saveGame(state: GameState): Promise<void> {
  const d = await db();
  await new Promise<void>((resolve, reject) => {
    const tx = d.transaction(STORE, 'readwrite');
    tx.objectStore(STORE).put(state, AUTOSAVE_KEY);
    tx.oncomplete = () => resolve();
    tx.onerror = () => reject(tx.error);
  });
}

export async function loadGame(): Promise<GameState | null> {
  const d = await db();
  const raw = await new Promise<GameState | undefined>((resolve, reject) => {
    const req = d.transaction(STORE, 'readonly').objectStore(STORE).get(AUTOSAVE_KEY);
    req.onsuccess = () => resolve(req.result);
    req.onerror = () => reject(req.error);
  });
  return raw ? migrate(raw) : null;
}

export async function clearGame(): Promise<void> {
  const d = await db();
  await new Promise<void>((resolve, reject) => {
    const tx = d.transaction(STORE, 'readwrite');
    tx.objectStore(STORE).delete(AUTOSAVE_KEY);
    tx.objectStore(STORE).delete(UNDO_KEY);
    tx.oncomplete = () => resolve();
    tx.onerror = () => reject(tx.error);
  });
}

const UNDO_KEY = 'turn-start';

/** The start of the current turn, so a reset still works after the app is reopened. */
export interface SavedTurnStart {
  turn: number;
  start: GameState;
  dirty: boolean;
  /** The state when the season began, for the Industry tab's before → now. */
  season?: GameState;
}

export async function saveTurnStart(record: SavedTurnStart | null): Promise<void> {
  const d = await db();
  await new Promise<void>((resolve, reject) => {
    const tx = d.transaction(STORE, 'readwrite');
    if (record) tx.objectStore(STORE).put(record, UNDO_KEY);
    else tx.objectStore(STORE).delete(UNDO_KEY);
    tx.oncomplete = () => resolve();
    tx.onerror = () => reject(tx.error);
  });
}

export async function loadTurnStart(): Promise<SavedTurnStart | null> {
  const d = await db();
  const raw = await new Promise<SavedTurnStart | undefined>((resolve, reject) => {
    const req = d.transaction(STORE, 'readonly').objectStore(STORE).get(UNDO_KEY);
    req.onsuccess = () => resolve(req.result);
    req.onerror = () => reject(req.error);
  });
  const start = raw ? migrate(raw.start) : null;
  const season = raw?.season ? migrate(raw.season) ?? undefined : undefined;
  return raw && start ? { ...raw, start, season } : null;
}
