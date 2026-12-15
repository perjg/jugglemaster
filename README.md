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

## Pattern Library

The included pattern library is based on the extended community pattern libraries for
both JuggleMaster and JuggleSaver along with patterns created to showcase the new capabilities.

Patterns with a known author are credited in the pattern library.

## Ports

| Port | Source | What it is |
|---|---|---|
| jmwasm | `src/jmwasm` | WebAssembly build of jmlib (WebGL 2) and a React web app (see `src/jmwasm/ui`) |
| jmapple | `src/jmapple` | Native SwiftUI apps for macOS, iOS, iPadOS and tvOS, plus a macOS screensaver |
| jmgtk | `src/jmgtk` | GNOME app (C++, gtkmm-4 and libadwaita) for Linux, packaged as a Flatpak; also runs on macOS |
| jmdlx | `src/jmdlx` | wxWidgets desktop app, kept to test the legacy fixed-function OpenGL renderer against the shader renderer |
| jmtui | `src/jmtui` | Terminal app (Rust) laid out like the web and Mac apps: the real renderer drawn offscreen, shown as images or half-block characters, or as aajm's ASCII art |
| jmlib-js | `src/jmlib-js` | JavaScript port of the JuggleMaster engine (2D), published to npm as `jmlib`; see its README |

Older ports (Palm OS, Pocket PC, Qt, aalib and more) are in [legacy](legacy/README.md).

### Web (jmwasm)

Needs Emscripten (`brew install emscripten`) and Node.js.

```bash
cd src/jmwasm
make            # builds jmwasm.js/.wasm and copies them and the pattern files into ui/public
cd ui
npm install
npm run dev     # the web app
```

`make serve` in `src/jmwasm` serves a bare test page at http://localhost:8000/jmwasm.html. See
[src/jmwasm/README.md](src/jmwasm/README.md) and [src/jmwasm/ui/DEVELOPMENT_RULES.md](src/jmwasm/ui/DEVELOPMENT_RULES.md).

### Apple (jmapple)

Needs Xcode and XcodeGen (`brew install xcodegen`). The Xcode project is generated, not committed.

```bash
cd src/jmapple
make help
make build          # tvOS, iOS, macOS and the screensaver
make test           # JMKit, JugglerKit and UI tests on macOS and the simulators
make install-saver  # copies the screensaver to ~/Library/Screen Savers
```

See [src/jmapple/README.md](src/jmapple/README.md).

### Linux (jmgtk)

Needs Meson, CMake, and gtkmm 4.12+, libadwaita 1.8+ and libepoxy (on Linux also the OpenGL ES development
package). On macOS: `brew install meson ninja cmake pkgconf gtkmm4 libadwaita libepoxy`.

```bash
cd src/jmgtk
./build.sh                                        # meson setup (first time) and meson compile
./run.sh 'https://jugglemaster.net/?pattern=531'  # builds, then runs
```

It works like the Mac app: the menu with Siteswap, Pattern, Settings and About tabs, the quick bar on the stage,
the same single-key commands and the info, share and shortcuts sheets. See [src/jmgtk/README.md](src/jmgtk/README.md)
for the Linux packages, installing, the Flatpak and the keys.

### Desktop (jmdlx)

Needs wxWidgets (`brew install wxwidgets`) and sqlite3.

```bash
cd src/jmdlx
USE_SHADERS=0 make osx   # legacy fixed-function rendering (the default)
USE_SHADERS=1 make osx   # shader rendering, as on the web and Apple ports
open JuggleMaster.app
```

Run `make clean` when switching `USE_SHADERS`: the Makefiles do not track the flag, and `make clean` also
cleans jmlib. From the command line:
`JuggleMaster.app/Contents/MacOS/JuggleMaster [-p named-pattern] [-s style] [siteswap]` (`--help` lists
the options). 3D mode, auto-rotate, the siteswap overlay and colored balls are under Options.
`Makefile.cfg` at the top level switches optional features such as MPEG export (needs ffmpeg).

### Terminal (jmtui)

Needs Rust, CMake, make and a C++ compiler; on Linux also the EGL and GLES development packages (see its README).

```bash
cd src/jmtui
cargo run --release -- 'https://jugglemaster.net/?pattern=531'
```

Best in a terminal that shows images (Ghostty, Kitty, WezTerm, iTerm2, or Sixel); `g` switches to half-blocks and to retro ASCII art.
The keys are the web and Mac apps': `p` and `s` open the menu, `?` lists the keys.
See [src/jmtui/README.md](src/jmtui/README.md) and `man src/jmtui/jmtui.1`.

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
