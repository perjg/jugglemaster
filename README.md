# JuggleMaster / JuggleSaver

A 3D juggling simulator with full vanilla, sync and multiplex siteswap support as well
as passing and bounce pattern support. It has full support for Prechac notation for passing
as well as ladder and causal diagrams for any pattern.

It is available for a variety of platforms.
The main web version is available on https://jugglemaster.net

## Jmlib

Jmlib is the main library that contains both JuggleMaster and JuggleSaver engines:

* **JuggleMaster**: The engine from the original DOS version, by Ken Matsuoka.
  It supports vanilla, multiplex and sync siteswaps.
  It has been enhanced to draw in 3D.

* **JuggleSaver**: Based on the original Windows screensaver and open source Linux
  screensaver Juggler3D. The original engine is 3D, and supports clubs, rings and balls.
  It has been extended to support multiplex and sync siteswaps, as well as passing,
  bouncing, behind the back throws and more. It can also be programmed to do routines.

A JuggleSaver ring throw marked `r!` starts and ends flat. Try `3r!` for a cascade
of pancakes, `3r!*2` for doubles or `3r!*-1` to reverse the flip. Mix upright and
flat throws with `3r! 3r 3r`. The ring changes grip during the carry.

## Pattern Library

The included pattern library is based on the extended community pattern libraries for
both JuggleMaster and JuggleSaver along with patterns created to showcase the new capabilities.

Patterns with a known author are credited in the pattern library.

## Ports

| Port | What it is |
|---|---|
| [jmwasm](src/jmwasm/README.md) | The web app: jmlib in WebAssembly (WebGL 2) with a React UI |
| [jmapple](src/jmapple/README.md) | Native SwiftUI apps for macOS, iOS, iPadOS and tvOS, plus a macOS screensaver |
| [jmandroid](src/jmandroid/README.md) | Native Android app (Kotlin, Jetpack Compose and Material 3) |
| [jmgtk](src/jmgtk/README.md) | GNOME app (GTK 4 and libadwaita) for Linux; also runs on macOS |
| [jmtui](src/jmtui/README.md) | Terminal app (Rust), in 3D on terminals that show images, or as character art |
| [jmdlx](src/jmdlx/README.md) | wxWidgets desktop app, kept to test the legacy OpenGL renderer |
| [jmlib-js](src/jmlib-js/README.md) | JavaScript port of the JuggleMaster engine (2D), published to npm as `jmlib` |

Older ports (Palm OS, Pocket PC, Qt, aalib and more) are in [legacy](legacy/README.md).

## Tests

```bash
cd tests/engine && make check   # JuggleSaver engine golden, passing and diagram tests (no GL)
cd tests && npm install && npx playwright install chromium
npx playwright test             # visual regression of the wasm renderer; build jmwasm first
```

See [tests/README.md](tests/README.md).

## Licence and credits

jmlib is under the Modified BSD License ([COPYING.jmlib](COPYING.jmlib)); jmdlx and the legacy ports
are under the GPL ([COPYING](COPYING)). See [LICENSE](LICENSE) and [CREDITS](CREDITS).
