#!/bin/bash

# Builds jmgtk and runs it; arguments go to jmgtk (e.g. a link: ./run.sh 'pattern=531&mode=3d').

set -e

cd "$(dirname "$0")"

./build.sh

# Homebrew's GTK finds its settings schemas only through XDG_DATA_DIRS
if [ "$(uname)" = "Darwin" ] && command -v brew > /dev/null; then
  share="$(brew --prefix)/share"
  case ":${XDG_DATA_DIRS}:" in
    *":$share:"*) ;;
    *) export XDG_DATA_DIRS="$share${XDG_DATA_DIRS:+:$XDG_DATA_DIRS}" ;;
  esac
fi

exec ./build/jmgtk "$@"
