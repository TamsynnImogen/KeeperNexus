#!/bin/sh
# Run the development build with the same data layout as the native game.
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
exe="${KFX_BUILD_DIR:-$root/out/bevy}/keeperfx"
data="${KFX_GAME_DIR:-$root/out/stock-run}"
if [ ! -x "$exe" ] || [ ! -f "$data/keeperfx.cfg" ]; then
    echo "Build the game and point KFX_GAME_DIR at your data. See docs/keeperfx-rust.md." >&2
    exit 1
fi
case "$exe" in /*) ;; *) exe="$PWD/$exe" ;; esac
export XDG_DATA_HOME="${XDG_DATA_HOME:-$root/out/bevy-user-data}"
if [ "$#" -eq 0 ]; then
    set -- -nointro -campaign nexus_sandbox -level 30000
fi
cd "$data"
exec "$exe" "$@"
