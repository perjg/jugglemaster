# Legacy ports

The below ports are kept for historical purposes and are no longer maintained.
They are all based on the original JuggleMaster engine, and are 3D only.

A cross-platform wxwidgets version, jmdlx is still maintained as a way to test
the legacy renderer, but it does not get all the new features.

All ports build against older versions of jmlib, and may no longer compile and
run fully.

See [README.md](../README.md) for the maintained ports.

| Port | Platform | Source | Status |
|---|---|---|---|
| AAJM | Terminals (aalib), Unix, DOS | `aajm` | Unmaintained |
| JMPalm | Palm OS | `jmpalm` | Unmaintained |
| JMPocket | Pocket PC (before 2003) | `jmpocket` | Unmaintained |
| JMWin | Windows / Pocket PC 2003+ | `jmwin` | Unmaintained |
| JMQt | Sharp Zaurus / Qt | `jmqt` | Unmaintained |
| JMCocoa | Mac OS X (Cocoa) | `jmcocoa` | Never completed; replaced by `src/jmapple` |
| JMTouch | iPhone OS | `jmtouch` | Abandoned; replaced by `src/jmapple` |
| JMWidget | Dashboard widget (JavaScript) | `jmwidget` | Unmaintained |
| jmts | jmlib for TorqueScript | `jmts` | Unmaintained |

`misc` holds odds and ends from the same era. [ChangeLog](ChangeLog) covers releases up to 2006.

## History

JuggleMaster was written in C for DOS by Ken Matsuoka (version 1.60, 1995-1996). Per Johan Groland
ported it to C++ as the platform-independent library jmlib, and ported it to Palm OS, Pocket PC,
Windows and web. Gary Briggs (Chunky Kibbles) wrote the wxWidgets port JMDlx, which runs on Linux,
Windows and Mac OS, and AAJM. Greg Gilbert and catstar wrote the Qt port. Tom Davie (Scotch Tom)
started the Cocoa port.

## Building (historical notes)

### JMDlx on Linux and Windows

You need wxWidgets (http://www.wxwidgets.org). On Linux and other Unix systems, run `make jmdlx` in the
top-level directory; the binary ends up in `bin`. For macOS see [README.md](../README.md).

On Windows, extract `VisualStudio.zip` (or `VisualStudio_3D.zip` for 3D) or `dev-cpp.zip` (Bloodshed
Dev-CPP) where it is and build. 3D needs `OPENGL_SUPPORT` defined, `opengl32.lib`, and a wxWidgets build
with `wxUSE_GLCANVAS`.

Optional features such as MPEG export (needs ffmpeg) are switched on in `Makefile.cfg` at the top level.

### JMPocket

Needs Microsoft Embedded Visual Tools 3.0 (2002 Edition) and the Pocket PC 2000 SDK; JMPocket does not
run properly in the Pocket PC 2002 emulator. The project file is `jmpocket/JMPocket.vcw`. JMPocket
looks for the pattern library in My Documents, named `patt_e.jm` or `patterns.jm`.

### JMPalm

Needs PRC-TOOLS and Palm OS Developer Suite (PODS). Import the project in `jmpalm` into a PODS
workspace, or run `make` there. A PilRC resource file is included, but the makefile and resources need
tweaking to use it. Sony-specific hardware support needs Sony's headers (see `sony.txt`); without them,
turn off `SONY_SUPPORT` in the makefile.

### AAJM

Needs aalib 1.4 or later (http://aa-project.sf.net). Run `make aajm` in this directory. This
builds `bin/aajm` and `bin/aajm-remote` (remote control for aajm).

### JMQt

Needs Qt. Run `make jmqt` in this directory; the binary ends up in `bin`.

### JMCocoa

Open the Xcode project in `jmcocoa` and build.

### Preprocessor symbols used only by legacy ports

* `SMALL_MEMORY_DEVICE`: smaller JuggleMaster memory use, losing patterns with very many balls (Palm OS).
* `JMWIN`: needed for OpenGL in JMWin only.
