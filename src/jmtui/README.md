# jmtui

A terminal version of JuggleMaster.

It is a modern remake of aajm, see `legacy/aajm`.

If you run it on a modern terminal such as ghostty or an application based on libghostty,
it will run in full 3D with the same graphics as the web and desktop versions.

It also supports various character-based rendering methods, including flat 2D ASCII art.
Use the hotkey 'g' to switch between the different rendering methods.

It is mostly meant for fun: For actual use you are probably better off with one of the
native ports or the web version (https://jugglemaster.net)

## Build and run

Needs a recent stable Rust (rustup), CMake, make and a C++ compiler; on Linux also the EGL and GLES development
packages. On Debian and Ubuntu: `build-essential cmake libegl-dev libgles-dev`.

```bash
cd src/jmtui
cargo run --release                                     # the default pattern
cargo run --release -- 'https://jugglemaster.net/?pattern=531&stage=park'
cargo run --release -- 'pattern=97531&diagram=ladder'   # or only a link's query
cargo run --release -- --renderer retro
```

The binary is `target/release/jmtui`. `jmtui --help` lists the options, `man ./jmtui.1` is the full manual.

## Use

It works like the web and Mac apps: `p` and `s` open the menu, `[` `]` step through patterns, `?` lists the
keys, `q` quits.

`g` switches how the juggler is drawn (`--renderer` picks one at start):

| Renderer | |
|---|---|
| `image` | 3D as images (Kitty graphics, iTerm2 or Sixel) |
| `halfblock` | 3D as half-block characters |
| `sextant`, `octant` | 3D as sharper block characters (needs a font that has them) |
| `retro` | 2D as ASCII art, as aajm |

| Terminal | Starts with |
|---|---|
| Ghostty, Kitty, WezTerm | image |
| iTerm2, foot, Windows Terminal | half-blocks (image flickers) |
| Terminal.app, terminals without 24-bit colour | retro |

Settings are kept in `~/.config/jmtui/`.

## Develop

```bash
cargo test
cargo clippy --all-targets
cargo fmt --check
```
