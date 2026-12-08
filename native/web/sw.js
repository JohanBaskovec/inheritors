/* The game's service worker, at the root of the site. It replaces the one the
 * TypeScript game registered here (sw.js at the same address), so returning
 * players move to this version on their next visit.
 *
 * Network first, the cache when offline: every file is fetched as usual and a
 * copy kept, so the game is always the latest online and still starts on a
 * plane. The TypeScript game under classic/ keeps its own worker and caches. */
const CACHE = 'inheritors-native';

self.addEventListener('install', () => self.skipWaiting());

self.addEventListener('activate', (event) => {
  event.waitUntil((async () => {
    // The TypeScript game's precache for this scope; leave classic/'s alone.
    for (const name of await caches.keys())
      if (name !== CACHE && !name.includes('/classic/')) await caches.delete(name);
    await self.clients.claim();
  })());
});

self.addEventListener('fetch', (event) => {
  const req = event.request;
  const url = new URL(req.url);
  if (req.method !== 'GET' || url.origin !== location.origin) return;
  const scope = new URL(self.registration.scope);
  if (!url.pathname.startsWith(scope.pathname) || url.pathname.startsWith(scope.pathname + 'classic/')) return;
  // Every page of the game is the same page.
  const key = req.mode === 'navigate' ? scope.href : url.href;
  event.respondWith((async () => {
    const cache = await caches.open(CACHE);
    try {
      // Always revalidated, so the page, its script and its WebAssembly come
      // from the same deploy (a 304 costs little).
      const res = await fetch(req.mode === 'navigate' ? new Request(req.url, { cache: 'no-cache', credentials: 'same-origin' }) : new Request(req, { cache: 'no-cache' }));
      if (res.ok) await cache.put(key, res.clone());
      return res;
    } catch (err) {
      const hit = await cache.match(key);
      if (hit) return hit;
      throw err;
    }
  })());
});
