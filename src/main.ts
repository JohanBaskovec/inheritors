import './ui/style.css';
import { registerSW } from 'virtual:pwa-register';
import { loadGame } from './save/storage';
import { startApp } from './ui/app';

async function boot() {
  const root = document.getElementById('app')!;
  let saved = null;
  try {
    saved = await loadGame();
  } catch (err) {
    console.warn('Could not load save', err);
  }
  startApp(root, saved);
}

boot();
// Offline install. Some hosts (embedded previews) refuse service workers; the game still runs.
try {
  registerSW({ immediate: true, onRegisterError: (err) => console.warn('Offline mode unavailable', err) });
} catch (err) {
  console.warn('Offline mode unavailable', err);
}
