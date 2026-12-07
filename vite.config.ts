import { defineConfig } from 'vitest/config';
import { VitePWA } from 'vite-plugin-pwa';

export default defineConfig({
  // Relative paths so the build works on GitHub Pages under /inheritors/ and anywhere else.
  base: './',
  // The simulation tests play whole games on the big map; CI machines are slower than a laptop.
  test: { testTimeout: 120000 },
  plugins: [
    VitePWA({
      registerType: 'autoUpdate',
      // The C/SDL preview is deployed beside the game under native/; don't answer its pages with the game.
      workbox: { navigateFallbackDenylist: [/\/native\//] },
      includeAssets: ['icon.svg', 'icon-192.png', 'icon-512.png'],
      manifest: {
        name: 'Inheritors',
        short_name: 'Inheritors',
        description: 'A turn-based sci-fi dynasty game: build a house that outlives every heir.',
        theme_color: '#06090d',
        background_color: '#06090d',
        display: 'standalone',
        orientation: 'any',
        start_url: '.',
        scope: '.',
        icons: [
          { src: 'icon-192.png', sizes: '192x192', type: 'image/png' },
          { src: 'icon-512.png', sizes: '512x512', type: 'image/png' },
          { src: 'icon-512.png', sizes: '512x512', type: 'image/png', purpose: 'maskable' },
        ],
      },
    }),
  ],
});
