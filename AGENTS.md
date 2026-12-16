# Agent notes

JuggleMaster: a juggling simulator with two engines (JuggleMaster and JuggleSaver) in the shared C++
library `src/jmlib`. See [README.md](README.md) for the ports; each port's README says how to build it.

* Ports: `src/jmwasm` (WebAssembly; React UI in `src/jmwasm/ui`), `src/jmapple` (macOS, iOS, iPadOS,
  tvOS, macOS screensaver), `src/jmdlx` (wxWidgets; used to test the legacy renderer), `src/jmlib-js` (the
  JavaScript port of the JuggleMaster engine, published to npm as `jmlib`). The old ports are in `legacy/`:
  leave them alone.
* New ports copy the web/Mac app's structure (menu tabs, stage overlays, quick bar, command keys, sheets, colours and wording) and change only what the platform's own conventions require.
* Rendering: the legacy fixed-function renderer (`USE_SHADERS=0` jmdlx) must match the shader renderer
  (web, Apple, `USE_SHADERS=1` jmdlx) in the base scene: jugglers (with legs), objects, motion, colours,
  floor and shadows (blob shadows in legacy; see FEATURES.md).
  Shader-only effects are allowed to differ; each is marked "(shader only: <reason>)" in FEATURES.md.
* After changing jmlib, run `make` in `src/jmwasm` and `make check` in `tests/engine`.
* Web UI: follow `src/jmwasm/ui/DEVELOPMENT_RULES.md` (lint, build, i18n en+no).
* Every web setting is a query param, so any state can be linked to. What a link holds, and how it is read
  and written, is in the shared core (`src/jmlib/core`, `jm_state_*` in `jm_core.h`); the web
  (`src/jmwasm/ui/src/hooks/useUrlParams.ts`) and the Apple apps (`JMKit/Sources/JMKit/AppState.swift`)
  only keep their fields' types.
* The shared core (`src/jmlib/core`) has no GL: logic every port shares goes there, not into a port. After
  changing it, run `make check` in `tests/engine`, `make` in `src/jmwasm` and `make test-kit` in
  `src/jmapple`.
* jmgtk (`src/jmgtk`, C++ GNOME app with gtkmm-4 and libadwaita): `meson setup build`, `meson compile -C build`
  and `meson test -C build` there; `./build/jmgtk --screenshot out.png [link]` saves the window. Meson builds jmlib
  through its CMake module on `src/jmlib/CMakeLists.txt`, with `JMLIB_GL_CORE` on macOS (GTK only gives a core
  profile there) and GLES on Linux. User-facing strings are in `src/strings.h`, worded as the Apple apps' and
  translated in `po/nb.po` (`meson compile -C build jmgtk-update-po`, then translate the new entries).
* Apple: `make build`, `make test` and `make lint` in `src/jmapple`; user-facing strings in en and nb.
* jmtui (`src/jmtui`, Rust terminal app): `cargo build`, `cargo test`, `cargo clippy --all-targets` and
  `cargo fmt --check` there. It builds jmlib unchanged through `src/jmlib/CMakeLists.txt` and takes all shared
  logic from the core; its GL is CGL with the legacy profile on macOS (`JMLIB_GLES=OFF`) and EGL with GLES 3
  on Linux. Its keys are the core's command table plus the terminal's own (`src/keys.rs`), listed in its man
  page `jmtui.1` (`tests/docs.rs`); app.json holds what the Mac app keeps in its defaults.
* jmandroid (`src/jmandroid`, Kotlin Android app with Jetpack Compose and Material 3): `./gradlew assembleDebug`,
  `./gradlew lint` and, with a device or emulator connected, `./gradlew connectedDebugAndroidTest` there. Gradle
  builds jmlib unchanged through `src/jmlib/CMakeLists.txt` (GLES 3) with the JNI face in
  `app/src/main/cpp/jni.cpp`, and the Kotlin kit, engine and model follow the Apple apps' JMKit and JugglerKit
  file by file; the engine runs on the main thread with its own EGL context. Its strings are the Apple apps':
  change the catalog, then run `scripts/strings.py`.
* Pattern library: `data/library/` (JSON; `schema.json` describes it). The web and Apple apps read and
  query it through the shared core (`jm_library_*`, `src/jmlib/core/library.cpp`), and `make check` in
  `tests/engine` checks it (`library_test`, `core_library_test`). The classic files `data/patterns.jm`
  and `data/moresites.txt` stay as they are, for download and jmdlx; `data/moresites.txt` uses CRLF
  line endings: keep them.
