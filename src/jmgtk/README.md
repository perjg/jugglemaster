# jmgtk

A native GNOME version of JuggleMaster / JuggleSaver.

It is made for Linux, but can also run on macOS with Homebrew's GTK.

## Build and run

### macOS

```bash
brew install meson ninja cmake pkgconf gtkmm4 libadwaita libepoxy
cd src/jmgtk
./run.sh        # builds and runs
```

### Linux

Needs gtkmm 4.12 or later and libadwaita 1.8 or later (Debian 14, Ubuntu 25.10, Fedora 43 or later):

- Debian, Ubuntu: `meson ninja-build cmake g++ gettext libgtkmm-4.0-dev libadwaita-1-dev libepoxy-dev libgles-dev`
- Fedora: `meson ninja-build cmake gcc-c++ gettext gtkmm4.0-devel libadwaita-devel libepoxy-devel libglvnd-devel`

```bash
cd src/jmgtk
meson setup build
meson compile -C build
./build/jmgtk
meson install -C build   # optional
```

### Flatpak

```bash
cd src/jmgtk
flatpak install flathub org.gnome.Platform//51 org.gnome.Sdk//51
flatpak-builder --user --install --force-clean build-flatpak flatpak/net.jugglemaster.JuggleMaster.json
flatpak run net.jugglemaster.JuggleMaster
```

## Use

```bash
jmgtk                                          # the pattern and settings from last time
jmgtk 'https://jugglemaster.net/?pattern=531'  # a jugglemaster.net link, or only its query
jmgtk --screenshot out.png [link]              # save the window as a PNG, then quit
```

It works like the web and Mac apps. `?` lists the keys. Drag on the juggler to turn the camera, scroll to zoom,
double-click for auto-rotate.

Settings are kept in `~/.config/jmgtk/jmgtk.ini`.

## Develop

```bash
meson test -C build
```
