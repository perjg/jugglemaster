# Agent notes

JuggleMaster: a juggling simulator with two engines (JuggleMaster and JuggleSaver) in the shared C++
library `src/jmlib`. See [README.md](README.md) for the ports and how to build them.

* Ports: `src/jmwasm` (WebAssembly; React UI in `src/jmwasm/ui`), `src/jmapple` (macOS, iOS, iPadOS,
  tvOS, macOS screensaver), `src/jmdlx` (wxWidgets; used to test the legacy renderer). Everything else
  in `src/` is legacy: leave it alone.
* Rendering: the legacy fixed-function renderer (`USE_SHADERS=0` jmdlx) must match the shader renderer
  (web, Apple, `USE_SHADERS=1` jmdlx) in the base scene: jugglers (with legs), objects, motion, colours,
  floor and shadows (blob shadows in legacy; see FEATURES.md).
  Shader-only effects are allowed to differ; each is marked "(shader only: <reason>)" in FEATURES.md.
* After changing jmlib, run `make` in `src/jmwasm` and `make check` in `tests/engine`.
* Web UI: follow `src/jmwasm/ui/DEVELOPMENT_RULES.md` (lint, build, i18n en+no).
* Every web setting is a query param (`src/jmwasm/ui/src/hooks/useUrlParams.ts`), so any state can be
  linked to. The Apple apps read the same links: keep `src/jmapple/JMKit/Sources/JMKit/AppState.swift`
  in step.
* Apple: `make build`, `make test` and `make lint` in `src/jmapple`; user-facing strings in en and nb.
* Pattern library: `data/library/` (JSON; `schema.json` describes it). The web and Apple apps read it,
  and `make check` in `tests/engine` checks it (`library_test`). The classic files `data/patterns.jm`
  and `data/moresites.txt` stay as they are, for download and jmdlx; `data/moresites.txt` uses CRLF
  line endings: keep them.
