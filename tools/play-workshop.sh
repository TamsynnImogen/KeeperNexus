#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
dir="$root/out/corridor"
export KFX_BUILD_DIR="$dir/build"
export KFX_GAME_DIR="$dir/workshop"
export XDG_DATA_HOME="$dir/profile-workshop"
exec "$root/tools/play-keeperfx-rust.sh" "$@"
