#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
dir="$root/out/corridor"
export KFX_BUILD_DIR="$dir/build"
export KFX_GAME_DIR="$dir/den"
export XDG_DATA_HOME="$dir/profile-den"
exec "$root/tools/play-keeperfx-rust.sh" "$@"
