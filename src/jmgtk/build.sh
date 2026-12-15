#!/bin/bash

# Builds jmgtk into build/, setting the build folder up the first time.

set -e

cd "$(dirname "$0")"

if [ ! -f build/build.ninja ]; then
  meson setup build
fi
meson compile -C build
