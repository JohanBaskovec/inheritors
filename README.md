# Inheritors

A deep, turn-based sci-fi dynasty game for mobile and desktop. Play it at the project's GitHub Pages site; Android testers get the latest build as `inheritors.apk` from the [android-latest](https://github.com/JohanBaskovec/inheritors/releases/tag/android-latest) pre-release.

The game is written in C with SDL3 in `native/` (see "The native port" in DESIGN.md and the commands in CLAUDE.md). The original TypeScript version below is kept playable under `classic/` on the site. See [DESIGN.md](DESIGN.md) for the game design and [TURN_FLOW.md](TURN_FLOW.md) for the screens.

**Status:** Phase 4 (living world) in progress: the Weave's forests, moods and memory, and the biomass chain. Phase 3 (rivals), first pass: rival houses with their own dynasties and holdings, influence, a council that votes on laws, schemes, armies, sieges and wars. Phase 2 (dynasty): a family that ages, marries, has children and dies, with succession, uploaded ancestors, event cards and a chronicle, on top of the Phase 1 economy (production chains, logistics, colonists, automation, a dynamic market and contracts). See the Phase 2 spec in DESIGN.md.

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

Pushes to `main` run the tests and deploy to GitHub Pages via `.github/workflows/deploy.yml`: the native web build at the root, this TypeScript build under `classic/`. `.github/workflows/android.yml` publishes the Android test build. Enable it once in the repository settings: Settings → Pages → Source: GitHub Actions.
