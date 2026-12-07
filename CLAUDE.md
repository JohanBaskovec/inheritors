# Inheritors

Turn-based sci-fi dynasty game (TypeScript, Vite, PWA). Read `DESIGN.md` and `TURN_FLOW.md` before building features; keep `DESIGN.md` up to date.

## Git

- Always push finished work to `main`, as well as to any working branch. Pushes to `main` deploy the game to GitHub Pages.
- Run `npm test` and `npm run build` before pushing; don't push a failing build.

## Saves

- Until the game is released, old saves don't need to keep working. Change the save format freely: no migrations, no compatibility code. When a change breaks saves, bump `SAVE_VERSION` so old saves are discarded cleanly instead of loading broken.

## Commands

- `npm run dev`: local dev server
- `npm test`: simulation tests, including the balance check in `tests/balance.test.ts`
- `npm run build`: typecheck and production build
