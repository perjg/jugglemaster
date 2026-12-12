# JuggleMaster

A juggling simulator. It animates any valid siteswap, including multiplex, synchronous and passing
patterns, and comes with a library of more than a thousand patterns. It runs in the browser at
https://jugglemaster.net/ and as native apps for Mac, iPhone, iPad and Apple TV.

Two engines share one library (`src/jmlib`):

* **JuggleMaster**: Ken Matsuoka's original siteswap engine (vanilla, multiplex and sync siteswaps,
  styles such as Mills Mess). Drawn in 2D or 3D.
* **JuggleSaver**: Brian Apps' 3D engine (from JuggleSaver and Juggler3D), with clubs and rings, throw
  positions and spins, throws from behind the back (`3~33`), and passing between up to 8 jugglers. The passing notations are described in
  `src/jmlib/jugglesaver/js_passing.h`.

Any plain siteswap goes to JuggleMaster; patterns only JuggleSaver understands go to JuggleSaver.

## Ports

| Port | Source | What it is |
|---|---|---|
| jmwasm | `src/jmwasm` | WebAssembly build of jmlib (WebGL 2) and the React web app in `src/jmwasm/ui` |
| jmapple | `src/jmapple` | Native SwiftUI apps for macOS, iOS, iPadOS and tvOS, plus a macOS screensaver |
| jmdlx | `src/jmdlx` | wxWidgets desktop app, kept to test the legacy fixed-function OpenGL renderer against the shader renderer |

Older ports (Palm OS, Pocket PC, Qt, aalib and more) are listed in [LEGACY-PORTS.md](LEGACY-PORTS.md).

## Controls

The web and Apple apps share one set of commands: the quick bar along the bottom of the stage, the
keyboard shortcuts and the help screen (press `?`, or More › Shortcuts and controls) all come from one
table, `src/jmwasm/ui/src/lib/commands.ts` on the web and `JugglerKit/Sources/Commands.swift` on Apple,
kept in step. On Apple TV, ◀ ▶ step through the patterns and ▲ ▼ change the speed.

Objects come in kinds and looks (the Objects picker, `object=` in a link): balls (standard, solid, beanbag,
stage, silicone), clubs (standard, slim, fish) and rings (standard, two-tone), or a random look of a kind for
each object. Clubs also have a decoration (`decoration=`): standard, white handle, stripes, bands, single colour,
spiral, glitter, or random. Bounce patterns bounce silicone balls.

The siteswap generator (the Siteswap tab's Generator, and Generate patterns in the TV's siteswap panel) lists
every vanilla, sync, multiplex, two-juggler passing or bouncing pattern for a number of objects, a period and a
highest throw (`src/jmlib/generator.h`, `jm_generate`). While one of its patterns plays, the previous and next
pattern commands step through its list.

The passing editor (experimental; `e`, or Edit as passing pattern in the Site tab; web only for now) shows a
passing pattern written `<…|…>` or `J2:…` as a grid docked above the quick bar, one row per juggler and one
column per beat. It says which hand and beat go wrong as you edit, and plays the pattern whenever it works
(`src/jmlib/passing_check.h`, `jm_check_passing`). It opens on the passing pattern in the Site tab's field, on a
solo siteswap there shared by two jugglers (`633` as `J2:633`), or on the passing pattern playing.

## Web (jmwasm)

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

## Apple (jmapple)

Needs Xcode and XcodeGen (`brew install xcodegen`). The Xcode project is generated, not committed.

```bash
cd src/jmapple
make help
make build          # tvOS, iOS, macOS and the screensaver
make test           # JMKit, JugglerKit and UI tests on macOS and the simulators
make install-saver  # copies the screensaver to ~/Library/Screen Savers
```

See [src/jmapple/README.md](src/jmapple/README.md).

## Desktop (jmdlx)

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
