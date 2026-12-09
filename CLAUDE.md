# Inheritors

Turn-based sci-fi dynasty game. The game is the C11/SDL3 port in `native/` (web, desktop, Android); the original TypeScript, Vite and PWA version in `src/` is kept playable under `classic/` on the site. Read `DESIGN.md` and `TURN_FLOW.md` before building features; keep `DESIGN.md` up to date.

## Git

- Always push finished work to `main`, as well as to any working branch. Pushes to `main` deploy the game to GitHub Pages.
- Run `npm test` and `npm run build` before pushing; don't push a failing build.

## Saves

- Until the game is released, old saves don't need to keep working. Change the save format freely: no migrations, no compatibility code. When a change breaks saves, bump `SAVE_VERSION` so old saves are discarded cleanly instead of loading broken.

## Commands

- `npm run dev`: local dev server
- `npm test`: simulation tests, including the balance check in `tests/balance.test.ts`
- `npm run build`: typecheck and production build

## Native port (`native/`)

The game is being rewritten in C11 with SDL3 (see "The native port" in `DESIGN.md`). The simulation in `native/src/core/` must stay free of SDL. Native commands, from the repository root:

- Core tests: `cmake -S native -B native/build/core -DINH_BUILD_APP=OFF && cmake --build native/build/core && ctest --test-dir native/build/core` (`native/build/core/test_core NAME` runs only the suites whose names contain NAME)
- Desktop app: `cmake -S native -B native/build/desktop && cmake --build native/build/desktop && native/build/desktop/inheritors` (`--seed N`, `--demo`, `--select I|capital|barracks`, `--tab N`, `--market R`, `--report`, `--years N`, `--kill I`, `--event D:S`, `--person I`, `--house F`, `--war F`, `--occupy N`, `--aim`, `--gun`, `--survey`, `--unit I[:H[:D]]`, `--deal F`, `--court`, `--post I`, `--clan I`, `--weave`, `--commune`, `--robot`, `--mystery N`, `--ending K`, `--contracts`, `--opening N`, `--side N`, `--days N`, `--speed N`, `--burst K`, `--size WxH`, `--screenshot out.png`; see DESIGN.md)
- Web: `source <emsdk>/emsdk_env.sh && emcmake cmake -S native -B native/build/web && cmake --build native/build/web`, then serve `native/build/web/`
- Android APK: `cd native/android && ./gradlew assembleDebug` (needs `ANDROID_HOME` with NDK 28.2.13676358 and CMake 3.31.6)

CI (`.github/workflows/deploy.yml`) runs the core tests and the TypeScript tests, and deploys the native web build at the root of Pages with the TypeScript build under `classic/`; `.github/workflows/android.yml` builds the APK, screenshots it on an emulator and, from `main`, publishes it to testers as the `android-latest` pre-release. The web page's manifest, icons and service worker live in `native/web/`.

