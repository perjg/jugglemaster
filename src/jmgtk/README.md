# jmgtk

JuggleMaster as a GNOME app: C++ with gtkmm-4 and libadwaita, built with Meson. It juggles with the same
jmlib renderer as the web and Apple apps, and takes all shared logic (links, settings, pattern library,
Randomize, the generator, diagrams, the command table) from the shared core in `src/jmlib/core`. It is made for
Linux and ships as a Flatpak; it also runs on macOS with Homebrew's GTK. Its UI is the Mac app's (menu tabs,
stage overlays, quick bar, command keys, sheets, wording) in libadwaita's widgets.

App id `net.jugglemaster.JuggleMaster`; the binary is `jmgtk`.

## macOS

```bash
brew install meson ninja cmake pkgconf gtkmm4 libadwaita libepoxy
cd src/jmgtk
./run.sh                          # builds (./build.sh) and runs; arguments go to jmgtk, e.g. a link
```

`run.sh` puts Homebrew's `share` folder in `XDG_DATA_DIRS`; without it libadwaita finds no GSettings schemas and
prints `g_settings_schema_source_lookup: assertion 'source != NULL'` warnings, which are harmless. GTK on macOS only gives a desktop core-profile OpenGL context, so
the build sets `JMLIB_GL_CORE` and jmlib runs its OpenGL ES shaders as GLSL 330 core. macOS has no D-Bus session
bus, so each `jmgtk` start opens its own window rather than handing a link to the one already running.

`rm -rf build` frees the build folder (a few hundred MB).

## Linux

Needs a C++17 compiler, Meson (1.3 or later), Ninja, CMake, gettext, and the development packages of gtkmm 4.12
or later, libadwaita 1.8 or later, libepoxy and OpenGL ES (`glesv2`), for example:

- Debian 14 (testing), Ubuntu 25.10 or later: `meson ninja-build cmake g++ gettext libgtkmm-4.0-dev libadwaita-1-dev libepoxy-dev libgles-dev`
- Fedora 43 or later: `meson ninja-build cmake gcc-c++ gettext gtkmm4.0-devel libadwaita-devel libepoxy-devel libglvnd-devel`

libadwaita 1.8 is needed for `AdwShortcutsDialog` (Shortcuts and controls) and `AdwToggleGroup` (the menu's tabs
and the generator's choices), so older releases (Debian 13, Ubuntu 25.04, Fedora 42) can't build it.

```bash
cd src/jmgtk
meson setup build
meson compile -C build
./build/jmgtk
meson install -C build   # optional: the app, its .desktop file, AppStream metainfo, icons and translations
```

jmlib renders with OpenGL ES 3 in a `GtkGLArea`. With `desktop-file-validate` and `appstreamcli` installed,
`meson test -C build` checks the .desktop file and the metainfo.

### Flatpak

`flatpak/net.jugglemaster.JuggleMaster.json` builds on the GNOME 51 runtime. The runtime has no gtkmm, so the
manifest builds libsigc++, glibmm, cairomm, pangomm and gtkmm first. From `src/jmgtk`:

```bash
flatpak install flathub org.gnome.Platform//51 org.gnome.Sdk//51
flatpak-builder --user --install --force-clean build-flatpak flatpak/net.jugglemaster.JuggleMaster.json
flatpak run net.jugglemaster.JuggleMaster
```

The manifest builds the repository's working tree as it is (a `dir` source), not a commit. The QR code library
(Nayuki's qrcodegen, MIT) is vendored in `third_party/qrcodegen`, so the manifest needs no module for it.

## Running

```bash
jmgtk                                              # the pattern and settings from last time
jmgtk 'https://jugglemaster.net/?pattern=531'      # a jugglemaster.net link
jmgtk 'jugglemaster:?pattern=97531&engine=js'
jmgtk 'pattern=441'                                # or only the query
jmgtk --screenshot out.png [link]                  # save the window as a PNG after a few frames, then quit
```

Installed, the .desktop file registers the `jugglemaster:` URL scheme, and a link opened while the app runs
loads in its window. Share (`l`) shows the current state's link with Copy link and a QR code.

## The window

As the Mac app, with libadwaita's widgets in place of the Mac's:

- **Header bar**: the menu button (sidebar) on the left; on the right the main menu with Shortcuts and
  controls and About JuggleMaster.
- **Menu** (the sidebar), four tabs. Siteswap: the entry, green or red as you type with JM/JS badges for the
  engines that can juggle it (Enter plays it), quick settings (style, engine, mode, objects), the Generator and
  Recent siteswaps (star to keep, × to remove). Pattern: search (up to 50 results), the category and pattern
  pickers with ‹‹ ›› and ‹ › steps, quick settings and Recent patterns. Settings, in the Mac's order, with an
  Experimental section. About: authors, contributors, patterns, copyright, and the library as JuggleMaster and
  JuggleSaver files (and the original files) to save.
- **Stage**: the siteswap and pattern title at the top, Paused top-left, the diagram strip on its side and the
  quick bar at the bottom. The quick bar holds category, pattern, speed, objects, view and engine by default;
  the rest are under More (⋮), with Edit quick bar to pin and unpin. Each control's key is in its tooltip.
  While Randomize runs, the quick bar fades out after a few seconds without input.
- **Sheets**: Pattern info (`i`); Share (`l`): the pattern sheet with its start, throws, causal diagram, link,
  QR code, Copy link and Print (the print dialog also saves a PDF); Shortcuts and controls (`?`).
- **Compact**: below 640 px wide the menu becomes an overlay with a Close button.

Drag on the juggler to turn the camera, with the right or middle button or Shift to move it; scroll to zoom;
double-click to turn Auto-rotate on or off.

## Keys

Single keys work while neither a text field nor a sheet has the focus (the shared command table, as on the web
and the Mac):

| Key | | Key | |
|---|---|---|---|
| `p` | Pattern browser | `1`–`6` | Camera: left, front, right, high, back, top |
| `s` | Enter a siteswap | `+` `-` `0` | Zoom in, out, reset |
| `[` `]` | Previous, next pattern | `a` | Auto-rotate |
| `{` `}` | Previous, next category | `f` | Full screen |
| `r` | Random pattern | `i` | Pattern info |
| Space | Pause or play | `l` | Share |
| `,` `.` `/` | Slower, faster, base speed (1×) | `d` | Next diagram |
| `o` | Next object type | `t` | Siteswap on screen |
| | | `?` | Shortcuts and controls |

The Mac menu bar's shortcuts work too, with Ctrl in place of ⌘ on Linux (⌘ on macOS), for example Ctrl+] for
the next pattern, Ctrl+I for Pattern info, Ctrl+2 and Ctrl+3 for 2D and 3D, and Ctrl+? for the shortcuts; F11
is full screen.

Settings are kept in `$XDG_CONFIG_HOME/jmgtk/jmgtk.ini` (usually `~/.config/jmgtk/jmgtk.ini`, on macOS too): the
last state, the remembered settings, Recent, the generator's choices and whether it is open, the quick bar's
pinned controls and whether the shortcuts hint was shown. `--screenshot` runs read it but never write it.

The pattern library is read from `<prefix>/share/jmgtk/library` when installed, else from `data/library` in the
source tree.

## Translations

User-facing strings are in `src/strings.h` (worded as the Apple apps), translated with gettext through `po/`;
`po/nb.po` is Norwegian Bokmål. The .desktop file and the metainfo are translated through `po/` too. After
changing a string: `meson compile -C build jmgtk-update-po`, then translate the new entries in `po/nb.po`.

## Not yet

- The Flatpak and the Linux build have not been built or run yet.
- The metainfo's screenshot URL (`https://jugglemaster.net/screenshots/jmgtk.png`) is a placeholder.
