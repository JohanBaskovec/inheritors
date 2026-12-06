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
registerSW({ immediate: true });
