#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
dir="$root/out/corridor"
export KFX_BUILD_DIR="$dir/build"
export KFX_GAME_DIR="$dir/graveyard"
export XDG_DATA_HOME="$dir/profile-graveyard"
exec "$root/tools/play-keeperfx-rust.sh" "$@"
