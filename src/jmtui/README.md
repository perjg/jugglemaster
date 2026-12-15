# jmtui

JuggleMaster in the terminal. jmtui draws jmlib's real renderer offscreen and shows each frame in the
terminal, either as an image (Kitty graphics, iTerm2 inline images or Sixel) or as truecolor half-block
characters (`▀`), which any terminal with 24-bit colour can show, or as sharper sextant and octant characters; or,
as aajm (the old aalib port in `legacy/aajm`) did, the flat 2D view as ASCII art. `g` and the quick bar's Look
change how it looks.

It works like the web and Mac apps: the juggler with the siteswap over it and the quick bar under it, the menu
(`p`, `s`) with its Siteswap, Pattern, Settings and About tabs, the pattern info, pattern sheet and help as sheets,
and the same keys, colours and words (English and Norwegian). The terminal adds a few keys of its own (the arrows,
`m`, `g`, `Tab`, `Esc` and `q`), shows messages in the line above the quick bar and copies with OSC 52.

It is a Rust crate (ratatui and crossterm). `build.rs` builds jmlib and its core with
`src/jmlib/CMakeLists.txt` and a small C shim for the GL context (`csrc/glctx.c`), and embeds the pattern
library from `data/library`. Links, the library, search, Randomize, the settings' choices, the generator's
choices and the diagrams all come from the shared core (`jm_core.h`), as in the web and Apple apps.

GL: on macOS a windowless CGL context with the legacy profile (as the Mac app), on Linux EGL with OpenGL ES 3.
Frames are drawn into a framebuffer object and read back.

## Build and run

Needs a recent stable Rust (rustup), CMake, make and a C++ compiler; on Linux also the EGL and GLES development
packages. On Debian and Ubuntu: `build-essential cmake libegl-dev libgles-dev`.

```bash
cd src/jmtui
cargo run --release                                      # the default pattern
cargo run --release -- 'https://jugglemaster.net/?pattern=531&stage=park'
cargo run --release -- 'pattern=<3p|3p><3|3>&object=club&stage=theatre'
cargo run --release -- --renderer halfblock 'pattern=97531&diagram=ladder'
cargo run --release -- --snapshot out.png --size 1280x720 'pattern=441'
```

The binary is `target/release/jmtui`. `jmtui --help` lists the options and keys, `man ./jmtui.1` shows the
manual. The build folder (`target`, about 1 GB) can be removed with `cargo clean`.

```bash
cargo test      # unit tests, and tests/render.rs, which draws frames (needs a GL context)
cargo clippy --all-targets
cargo fmt --check
```

## Links

jmtui takes one link: a jugglemaster.net link, or just its query string (`pattern=531&mode=2d`). Every
setting the web app puts in a link works the same way; when no engine juggles the link's pattern, the default
pattern plays with the link's other settings, as in the Mac app. `l` opens the pattern sheet with a link to what is
juggled and its QR code, so it can be opened on the web or in another jmtui.

The sheet's Copy link copies it with OSC 52, which most terminals pass to the clipboard. In tmux it needs
`set -g set-clipboard on` (tmux's default, `external`, drops it).

## Renderers

`--renderer` picks how the juggler is drawn:

| Value | |
|---|---|
| `auto` | The one chosen last in this terminal, else the one it draws best with (the default; see below) |
| `image` | An image; jmtui stops with an error when the terminal can not show one |
| `halfblock` | Half-block characters, even when the terminal can show images |
| `sextant` | Sextants: 2×3 pixels a cell (Unicode 13) |
| `octant` | Octants: 2×4 pixels a cell (Unicode 16) |
| `retro` | ASCII art, as aajm drew it |
| `kitty`, `iterm2`, `sixel` | That image protocol, whatever the terminal answers |

`auto` and `image` find the protocol from the environment (Kitty, Ghostty and WezTerm get Kitty graphics;
iTerm2 gets its inline images) and otherwise ask the terminal (Kitty graphics, then Sixel). Inside tmux and
screen only the question can tell, as images do not pass through them to the outer terminal; a tmux built
with Sixel (3.4 and newer) answers that it speaks Sixel and draws it in the outer terminal, if that can.

With `auto`, a terminal starts with what it draws best. Kitty graphics replaces one image in place each frame, so
Kitty, Ghostty and WezTerm get images. iTerm2's inline images and Sixel draw a new image over the cells each frame,
which flickers, so those terminals get half-blocks (images are still there with `g`). Without images, half-blocks
send a 24-bit colour for every cell: Terminal.app is too slow for that and a terminal without 24-bit colour
(`COLORTERM` not `truecolor` or `24bit`, and `TERM` not a `-direct` one) shows the wrong colours, so those get retro; other terminals half-blocks.

Images are drawn at 30 frames a second, the others at 60. `g` goes from image to half-blocks, sextants, octants and
retro and round again (past image when the terminal can show none); the quick bar's Look (`Look: Retro`) and the
renderer row at the top of the menu's Settings tab offer them all, and retro's options under them while retro
draws. The renderer chosen is the one jmtui starts with next time in the same terminal, unless `--renderer`
asks for another (or it is image and the terminal shows none, when the terminal's own default is used). The
terminal is `TERM_PROGRAM` (or `TERM` where that is not set); inside tmux or screen it is `tmux` or `screen`, as
what they pass on does not depend on the terminal outside.
The sheets and the quick bar's popups are drawn over half-blocks (or the others), as an image would cover them.

Sextants and octants split each cell into 2×3 or 2×4 pixels and show them in two colours, the character's and its
ground: the frame is drawn at that many pixels (by the cell's shape, as for half-blocks), and each cell's pixels
are split into two groups of like colour (2-means in RGB, starting from its two most different pixels), the
brighter group taking the character's colour. They need the characters: Ghostty draws them itself, other
terminals take them from the font (sextants from Unicode 13's Symbols for Legacy Computing, octants from Unicode
16's supplement, with some block elements and quadrants), so neither is ever a terminal's default.

Retro draws what aajm drew: the classic 2D JuggleMaster view (jmlib's flat renderer, for both engines; passing
patterns from the side) in grey, the juggler dim and the objects bright, each cell showing 2×2 pixels as the ASCII
character whose quarters match them best, as aalib does, in the terminal's own colours, with aajm's line
"Site: … Style: … Balls: …" at the top and "Paused" under it while paused. It draws the 2D view, the objects
each in its own colour and no trails whatever the settings say, and leaves the settings, and so what is
remembered and shared, as they are. The siteswap, the pattern title, the diagram and the quick bar show as with
half-blocks. Its options, for every terminal:

- Screen: the terminal's colours (at first), or a green (P1) or amber (P3) phosphor monitor's: the objects glow
  fully, the juggler dimly, on dark glass.
- Dithering: off (at first) or on: Floyd–Steinberg, as aalib's, spreads what each character misses of its cell's
  brightness over the cells after it (only to cells with something in them, so the ground stays clear).
- Style: monochrome, as aajm (at first), or colour, as libcaca's colour ASCII: the objects' characters in their
  colours, as the object colours setting colours them, and the juggler's in the terminal's own colour. On a phosphor screen a
  colour shows as its brightness.

A terminal on the same machine that takes Kitty graphics through shared memory or a temporary file (Ghostty and
Kitty do; jmtui asks at start) gets each frame that way instead of as base64 through the terminal; over ssh frames
go inline. A frame the terminal is not ready for is skipped, not queued, so the animation keeps its pace; when
frames get skipped, Kitty and iTerm2 images get fewer pixels (down to 640×400 worth), and more again once the
terminal keeps up (up to 1600×1000 worth).

`JMTUI_STATS=1` prints how long each stage of a frame took (render, readback, encode, write, waiting for the
terminal) and how many frames were shown and skipped when jmtui quits; `JMTUI_STATS=file` writes a line a second
to that file as well, for `tail -f` in another window.

## Keys

The keys are the web and Mac apps' (the shared command table, `jm_commands`), letters in either case; the
terminal adds the arrows, `m`, `g`, `Tab` and `q`.

| Key | What it does |
|---|---|
| `P` | Pattern browser |
| `S` | Enter a siteswap |
| `[` | Previous pattern |
| `]` | Next pattern |
| `{` | Previous category |
| `}` | Next category |
| `R` | Random pattern |
| `Space` | Pause or play |
| `,` | Slower |
| `.` | Faster |
| `/` | Base speed (1×) |
| `O` | Next object type |
| `1` | Camera: left |
| `2` | Camera: front |
| `3` | Camera: right |
| `4` | Camera: high |
| `5` | Camera: back |
| `6` | Camera: top |
| `+` | Zoom in |
| `-` | Zoom out |
| `0` | Reset zoom |
| `A` | Auto-rotate |
| `I` | Pattern info |
| `L` | Share |
| `D` | Next diagram |
| `T` | Siteswap on screen |
| `?` | Shortcuts and controls |
| `← →` | Previous or next pattern |
| `↑ ↓` | Faster or slower |
| `M` | Menu |
| `G` | Look: image, half-blocks, sextants, octants or retro |
| `Tab` | Quick bar |
| `Tab Shift-Tab` | Menu: next or previous tab |
| `↑ ↓ ← →` | Menu: move between its controls |
| `Enter Space` | Menu: use the control |
| `drag` | Turn the camera |
| `right-drag` | Move the camera |
| `scroll` | Zoom in or out |
| `double-click` | Auto-rotate |
| `click diagram` | Pause or play |
| `click names` | Category, Pattern: choose from the list |
| `Esc` | Close |
| `Q` | Quit |

`Ctrl-C` quits too. Keys go to the menu, a popup or a sheet while it is open:

- Menu (`p`, `s`): see below.
- Sheets (`i`, `l`, `?` and About's Details): `↑ ↓` and `PgUp PgDn` scroll, as does the wheel, and `Esc` or
  the `✕` closes; in the pattern sheet `Tab` moves among its buttons and `Enter` or `Space` uses one. The command
  keys do nothing while a sheet is up.
- Quick bar popups: the arrows move between the choices, `Enter` or `Space` takes one, `Esc` closes.

`r` shows a new random pattern now and keeps Randomize on, its next pick a full interval later; the quick bar's
Randomize starts or stops it.

Mouse, as on the Mac: dragging on the juggler turns the camera, dragging with the right or middle button (or with
Shift, where the terminal passes it on) moves it, scrolling on it zooms and a double click starts or stops
auto-rotation. A click on the diagram pauses when the throw clicked is made, or plays on when paused. Scrolling
over the menu or a popup moves through it.

## Menu

`p` and `s` open the web and Mac apps' menu on the left of the juggler: `p` on the Pattern tab with the keyboard in
the search, `s` on the Siteswap tab with the keyboard in the siteswap entry. The menu button (☰ in the quick bar, or
`m`) opens it on the tab used last (the first time on Pattern for a library pattern, else on Siteswap) with the
keyboard on the tab row, so `← →` go on to the other tabs; when the menu is open, it closes it (`m` is typed in a
text field). When the terminal is too narrow for the
menu and the juggler side by side, the menu takes the whole width (the apps' compact layout). Its tabs:

- Siteswap: the entry, green with JM and JS badges when an engine juggles what is typed, red when none does
  (`Enter` juggles it); style, engine, mode and objects; the generator (its choices, and the patterns it finds,
  which `[` `]` then step through); the recent siteswaps, with a star for the favourites and `×` to remove one.
- Pattern: the search (50 results at most); the category and pattern drop-downs, with `‹‹ ››` and `‹ ›` to step;
  style, engine, mode and objects; the recent patterns.
- Settings (⚙): first the renderer (and retro's options while retro draws), then every setting, in the Mac app's
  order (with the terminal's Show pattern name after Show Siteswap).
- About (ⓘ): the credits, Details (the engines' history) and the library files: the library exported as
  JuggleMaster's `patterns.jm` and JuggleSaver's `moresites.txt`, and the original files
  (`patterns-original.jm`, `moresites-original.txt`), saved in the folder typed (the current one at first; a file already there is kept).

`Tab` and `Shift-Tab` go to the next and previous tab, as do `← →` on the tab row. `↑ ↓` move between the rows,
`← →` between a row's controls (`PgUp PgDn` a page), and `Enter` or `Space` uses the control; a drop-down opens as a
list, which `↑ ↓` move through and `Enter` takes. In a text field the keys are typed (`Ctrl-U` clears it, `Ctrl-W`
deletes the last word); elsewhere the command keys work as on the juggler. The line at the bottom shows the hint for
the control the keyboard is on. `Esc` closes the menu, which keeps what was typed for the next time it opens. The mouse clicks the tabs, rows and controls, drags along the
sliders and scrolls the menu.

## Sheets

As in the Mac app, the info, share and help open as sheets over the juggler and the menu (an image under them goes
while they are up):

- Pattern info (`i`): the name, then the category, credits, engine, objects, jugglers, the height and dwell ratios,
  the site (and how it shows and is juggled where that differs), the style and its data.
- Pattern sheet (`l`, Share): the name, site, objects, jugglers and period, who starts with which hand, the starts
  and throws (with the passers' words), the legend and the causal diagram from the first throw; then the link
  beside its QR code, drawn black on white in half-blocks (when the terminal is too small to show it whole, a note
  says so). Copy link copies the link. A terminal has no print
  dialog, so Save (the apps' Print) saves the sheet as `<name>.txt` and the QR code as `<name>-qr.png` in the folder
  typed beside it (the current one at first; a file already there is kept).
- Shortcuts and controls (`?`): the keys by group, as in Help.

## Quick bar

The bottom row is the web and Mac apps' quick bar: the menu button (☰, as on the web and the iPhone; `m`), the
pinned controls in the command table's order with the terminal's Look after view (at first category, pattern,
speed, objects, view, look and engine), each
with its value where the apps show one and its keys, and More. Clicking a control uses it; `Tab` moves into the bar, `← →` (or `Tab`, `Shift-Tab`) along it, `Enter`
uses the control and `Esc` leaves. In `‹‹ Category ››` and `‹ Pattern ›` the arrows step; the name between them
opens the menu on the Pattern tab with the category or pattern drop-down open, to choose from straight away. Speed, objects and view open their choices in a popup above them, as the apps'
panels do; so does Look (`g`), with the renderers and, while retro draws, retro's options. Pins saved before Look
was a control get it once (`jmtui_look_added` in app.json), so unpinning it sticks. Pinned controls that do not fit the width go under More, with the controls not pinned; More's
"Edit quick bar" has a checkbox per control for being in the bar.

The line above the bar shows the messages; the first time, where the shortcuts are, and the next time, that `g`
changes the look (one hint a start, so they never crowd each other). While Randomize runs, the
bar hides after four seconds without a key or the mouse, and comes back with the next.

## Stage

As on the web and Apple apps, the siteswap is at the top (`t` shows or hides it), the throw being made in red and,
in a routine, the part being juggled on a faint red ground; passing patterns written per juggler get a row per
juggler, labelled A, B, … in the juggler's colour. A switch to another pattern shows its name under it for five
seconds, and the paused badge is at the top left. Above the siteswap, a line shows where a library pattern sits in
the library: its category and the categories above it, then its name, as the menu's drop-downs browse it (such as
`Siteswaps › 3 objects › Cascade`); a long path loses its start, keeping the name. While it shows, the name is not
shown again under the siteswap. A typed or generated siteswap has no path. Settings' Show pattern name turns it
off and on. Over half-blocks and retro they are drawn on the juggler; over an image they get lines of their own
above it.

`d` steps through no diagram, the ladder diagram and the causal diagram. The diagram is drawn with braille and
box-drawing characters, below the juggler or at its side (the link's `dside`).

## Language

The text is in English, or in Norwegian bokmål when the first of `LC_ALL`, `LC_MESSAGES` and `LANG` that is
set starts with `nb`, `no` or `nn`:

```bash
LANG=nb_NO.UTF-8 cargo run --release
```

## Settings file

As on the web, the settings a browser remembers (speed, view mode, stage, object styles, trails, diagram, siteswap
display, auto-rotate and the like; not the pattern) are saved in `$XDG_CONFIG_HOME/jmtui/settings.json`, or
`~/.config/jmtui/settings.json` when `XDG_CONFIG_HOME` is not set. It is a JSON object of link parameters:

```json
{
  "diagram": "ladder",
  "speed": "2",
  "stage": "park"
}
```

A link's own settings win over the remembered ones. Delete the file to go back to the defaults.

Beside it, `app.json` keeps what the Mac app keeps in its defaults: the quick bar's pins (`jm_quickbar`, the
controls' ids), whether the help hint was shown (`jm_help_hint`), the recent siteswaps and patterns
(`jm_recent_siteswaps`, `jm_recent_patterns`, as the web keeps them), the generator's choices (`jm_generator`) and
whether the generator is unfolded (`jm_generator_open`); and the terminal's own: the renderer chosen with `g` or in
Settings in each terminal (`jmtui_renderer`: `image`, `halfblock`, `sextant`, `octant` or `retro` by terminal, such
as `{"ghostty": "image", "Apple_Terminal": "retro"}`), retro's options for every terminal (`jmtui_retro`, such as
`{"screen": "green", "dither": true, "style": "color"}`; `screen` is `terminal`, `green` or `amber`, `style`
`mono` or `color`), whether the pattern's path shows (`jmtui_path_bar`, on at first), whether the hint for `g` was
shown (`jmtui_look_hint`) and whether Look was added to older pins (`jmtui_look_added`).

## Terminals

| Terminal | Images |
|---|---|
| Ghostty, Kitty, WezTerm | Kitty graphics |
| iTerm2 | iTerm2 inline images |
| foot, Windows Terminal, xterm (`-ti vt340`), tmux with Sixel | Sixel |
| Terminal.app, Alacritty, GNOME Terminal (VTE without Sixel) | half-blocks only |

Half-blocks, sextants and octants need 24-bit colour; sextants and octants need the characters too (Ghostty
draws them; elsewhere the font must have them). A terminal font with braille and box-drawing characters shows the diagrams best.
