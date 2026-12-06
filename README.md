# Inheritors

A deep, turn-based sci-fi dynasty game for mobile and desktop. See [DESIGN.md](DESIGN.md) for the game design and [TURN_FLOW.md](TURN_FLOW.md) for the screens.

**Status:** Phase 1 (economy), first pass: production chains, colonists, automation tiers and a dynamic market on a hex map, with autosave and offline install. See the Phase 1 spec in DESIGN.md.

## Run it

```sh
npm install
npm run dev      # local dev server
npm test         # simulation tests
npm run build    # production build in dist/
```

To try it on a phone on the same Wi-Fi: `npm run dev -- --host`, then open the printed network address.

## Layout

| Folder | What's in it |
| --- | --- |
| `src/data/` | Balance numbers and content: buildings, resources, terrain, factions, config. Tweak these, not the code. |
| `src/sim/` | The game rules: pure TypeScript, no screen code, deterministic from a seed. |
| `src/save/` | IndexedDB autosave with versioned saves. |
| `src/ui/` | Canvas hex map and DOM panels. |
| `tests/` | Vitest tests for the simulation rules, plus a balance check driven by a simple bot (`tests/bot.ts`). |

## Deploy

Pushes to `main` run the tests and deploy to GitHub Pages via `.github/workflows/deploy.yml`. Enable it once in the repository settings: Settings → Pages → Source: GitHub Actions.
