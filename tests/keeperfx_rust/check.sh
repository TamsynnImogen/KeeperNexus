#!/bin/sh
# Run from the repository root. Optionally supply logs from KFX_VERIFY_WORLD runs.
set -eu
cargo fmt --all --check
cargo clippy --locked --release --all-targets -- -D warnings
cargo test --release --locked
mkdir -p out/dig-reference
rustc -D warnings --edition=2021 --test src/kfx/rust/lib.rs -o out/dig-reference/core-tests
out/dig-reference/core-tests
if [ -n "${KFX_BASELINE_DIGGER:-}" ]; then
    sh tests/keeperfx_rust/compare.sh "$KFX_BASELINE_DIGGER"
else
    sh tests/keeperfx_rust/compare.sh
fi
for log in "$@"; do
    grep -F 'Rust Bevy world pass enabled with C++ vertex comparison' "$log"
    grep -F 'Started level ' "$log"
    grep -E 'Rust Bevy world pass submitted [1-9][0-9]* frames, [1-9][0-9]* vertices' "$log"
    if grep -E 'Rust world (rejected frame|ABI mismatch)' "$log"; then
        exit 1
    fi
done
