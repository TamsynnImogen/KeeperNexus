# Rust inside KeeperFX

The migration starts from the playable Keeper Nexus build at `db6ce65`, tagged
`nexus-pre-rust-20261216` and preserved on `legacy/keeperfx-nexus`. The earlier
standalone prototype is archived on `engine/rust-foundation` at `451dd6b`.
The active executable is `keeperfx`. Its maps, assets, saves, scripts, UI,
player hand, simulation clock and Imp task stack remain in use.

## Build and run on Linux

Follow the [native dependency guide](linux.md#building-from-source). For the
optional world pass install modern Cargo and Rust with rustfmt and Clippy.
The locked Bevy ECS crate requires Rust 1.95 or later. Local tests used 1.99.1.
Use a separate build directory to retain a reference executable.

```sh
cmake -S . -B out/bevy -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo \
    -DKFX_BEVY_RENDER=ON -DKFX_VERIFY_WORLD=OFF
cmake --build out/bevy --target keeperfx -j4
tools/play-keeperfx-rust.sh
tools/play-keeperfx-rust.sh -nointro -campaign keeporig -level 1
```

The launcher defaults to Sandbox level 30000. Set `KFX_GAME_DIR` to an installed
Keeper Nexus directory with `keeperfx.cfg`, the game data and Sandbox pack
(default `out/stock-run`). Use `RENDERER=OPENGL`. `KFX_BUILD_DIR` defaults to
`out/bevy`. Set `XDG_DATA_HOME` for a separate test profile. When it is unset
the launcher uses `out/bevy-user-data`. Game logs are written in the game
directory. Use a disposable data copy for regression runs.

With both CMake options off, the original C++ world path and dependency-free
rustc build remain available. The hand Makefile uses this path too. Use it for
older toolchains, including the Windows 7 target. Windows, macOS, hardware GPU
performance and the Bevy path on 32-bit builds have not been validated.

## What runs in Rust

* [Imp positions](../src/kfx/rust/dig_plan.rs) return four faces with three
  subtile offsets each. Workers approach the nearest side on the dominant
  axis first. A drop starts on the side sampled by KeeperFX's player RNG.
  Reinforcement uses the centre of each face. The [C host](../src/spdigger_stack.c)
  still checks the map, gold piles, occupied and incoming workers, and routes.
  Existing automatic work and pickup/drop controls are unchanged.
* [World extraction](../src/kfx/renderer/WorldExtract.h) copies the projection
  inputs, material decisions and per-corner depth into the existing frame
  buffers. The game thread owns writes until the usual frame handoff.
* The [Bevy ECS world](../src/kfx/rust/world_render.rs) belongs to one renderer.
  Two cached systems run synchronously on its render thread. Preparation
  converts triangles to the existing 18-float vertex format. Queueing validates
  draw ranges and merges adjacent geometry draws without crossing tile updates
  or atlas clears. Both vectors reuse capacity. A rejected frame emits no
  geometry commands.
* The GL callback uploads the Rust vertex buffer and executes the ordered draw
  operations. OpenGL still owns shaders, resources, sprites, shadows, lens
  effects and presentation. The software backend remains separate. No second
  application loop or graphics device is started. This is the first stage of
  moving the renderer to Rust. Bevy Render and wgpu are still outstanding.

The only new unsafe Rust is the world pass C ABI. The native handle must be
released exactly once after submissions stop. Native vectors are immutable
during the call and use matching C layouts. The Rust side checks record sizes
at startup. The callback consumes borrowed vertices before returning, never
retains pointers and never re-enters the pass. No packed map structures or
live creature pointers cross this boundary.

## Regression procedure

Configure first to generate `src/ver_defs.h`. The Linux comparison needs a C
compiler, SDL3 headers, Git and the baseline commit. For shallow checkouts set
`KFX_BASELINE_DIGGER` to a copy of the original `src/spdigger_stack.c`.

```sh
sh tests/keeperfx_rust/check.sh
cmake -S . -B out/bevy -DKFX_BEVY_RENDER=ON -DKFX_VERIFY_WORLD=ON
cmake --build out/bevy --target keeperfx -j4
```

Run the Sandbox and campaign as above. Exit normally after seeing the dungeon.
Copy `keeperfx.log` after each run before launching again. Pass both logs to the
same check script to require the comparison mode, level start, positive draw
totals and no rejected frames.

```sh
sh tests/keeperfx_rust/check.sh out/sandbox.log out/campaign.log
```

The comparison build calculates vertices through both paths on the same frame
and checks every field before upload. A positive error index identifies the
first differing vertex, counting from one. Negative status indicates invalid
input or a count mismatch. This check covers vertex values only. It cannot
establish pixel equivalence, GPU speed or complete gameplay parity. Disable
`KFX_VERIFY_WORLD` again and rebuild for normal development.

On 16 December 2026 the Linux checks passed 13 Cargo tests and the 10-test
core subset built directly with rustc. The differential harness compared
204,800 walking searches and 204,800 drop searches against the preserved C
code, using controlled map services and all 4,096 occupancy masks. Software
OpenGL comparison runs matched 2,876,604 vertices on 397 Sandbox frames and
2,014,482 vertices on 435 original campaign frames. With edge panning
disabled in a separate test profile, a further 170 Sandbox frames matched
6,011,760 vertices. Keeping the offscreen cursor at the edge otherwise pans
the camera away from the Heart. The pre-existing
`light_remove_light_from_list` error still appears on level shutdown.

## Next steps

1. Capture the ordered frame commands, material table, atlas updates and
   lightmap as a portable test fixture. Exercise front view and possession.
2. Feed those same batches to an offscreen wgpu pass. Compare colour and
   depth against OpenGL before switching the live backend. Track the cost
   of keeping both raw triangle snapshots and prepared vertices.
3. Move further Imp job decisions behind tested, deterministic interfaces.
   Preserve the RNG call sequence and compare task transitions on real maps.
