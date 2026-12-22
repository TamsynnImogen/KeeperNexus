#!/bin/sh
# Run at repository root after CMake configuration (src/ver_defs.h).
# An exported baseline spdigger_stack.c may be supplied in a shallow checkout.
set -eu
dir=out/dig-reference
mkdir -p "$dir"
if [ "$#" -gt 0 ]; then
    cp "$1" "$dir/baseline.c"
else
    git show db6ce65721c244a4a0c838e848a5526d4d9858cd:src/spdigger_stack.c >"$dir/baseline.c"
fi
sed -n -e '/^static long const dig_pos\[\]/p' \
    -e '/^void get_sorted_small_around_side_of_slab(/,/^}/p' \
    -e '/^long check_place_to_dig_and_get_drop_position(/,/^}/p' \
    -e '/^long check_place_to_dig_and_get_position(/,/^}/p' "$dir/baseline.c" >"$dir/original.inc"
sed -n -e '/^static struct KfxDigPlan plan_worker_faces(/,/^}/p' \
    -e '/^static long find_dig_position(/,/^}/p' \
    -e '/^long check_place_to_dig_and_get_drop_position(/,/^}/p' \
    -e '/^long check_place_to_dig_and_get_position(/,/^}/p' src/spdigger_stack.c >"$dir/current.inc"
rustc --edition=2021 -D warnings --crate-type staticlib -C panic=abort -O src/kfx/rust/lib.rs -o "$dir/libkfx.a"
cc -O2 -std=gnu11 -Isrc -I"$dir" -ffunction-sections -fdata-sections -Wl,--gc-sections \
    tests/keeperfx_rust/dig.c src/map_utils.c "$dir/libkfx.a" -ldl -lpthread -lm -o "$dir/compare"
"$dir/compare"
