import './ui/style.css';
import { registerSW } from 'virtual:pwa-register';
import { loadGame, loadTurnStart, type SavedTurnStart } from './save/storage';
import { startApp } from './ui/app';

async function boot() {
  const root = document.getElementById('app')!;
  let saved = null;
  let turnStart: SavedTurnStart | null = null;
  try {
    saved = await loadGame();
    turnStart = await loadTurnStart();
  } catch (err) {
    console.warn('Could not load save', err);
  }
  startApp(root, saved, turnStart);
}

boot();
// Offline install. Some hosts (embedded previews) refuse service workers; the game still runs.
try {
  registerSW({ immediate: true, onRegisterError: (err) => console.warn('Offline mode unavailable', err) });
} catch (err) {
  console.warn('Offline mode unavailable', err);
}
