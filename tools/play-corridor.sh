#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
mode=originals
if [ "${1:-}" = --baseline ]; then mode=baseline; shift; fi
dir="$root/out/corridor"
export KFX_BUILD_DIR="$dir/build"
export KFX_GAME_DIR="$dir/$mode"
export XDG_DATA_HOME="$dir/profile-$mode"
exec "$root/tools/play-keeperfx-rust.sh" "$@"
