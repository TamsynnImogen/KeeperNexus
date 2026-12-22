# Humanoid presets and clothing in Keeper Nexus

Each creature code gets one skinned model and one colour atlas. The high-detail
exporter bakes the current body and garment shapes, then generates progressively
simpler meshes that share the same animation clips. Make a working copy for each
creature and keep the master Blender files unchanged. Presets and outfit choices
are made at export time.

## Prepare a creature in Blender

1. Start from the CBBE or HIMBO humanoid master. Use one armature and bind the
   body and clothing to it. Use Z up and face negative Y. Set the desired shape
   keys on **each** piece and check the fit in several poses. Apply any geometry
   modifiers you need on a working copy. The exporter strips modifiers and
   evaluates the shape mix before simplifying the mesh.
2. Give every vertex bone weights. The exporter keeps the four strongest
   influences and normalizes them. Give each material a base colour image
   connected to Principled BSDF and keep the active UVs within the unit square.
   Images share a 1024 × 1024 atlas by default. Bake procedural materials first.
3. On the garment, paint the **KN_Cloth** vertex group. Leave the collar,
   waistband and other seams unweighted. Gradually increase weights toward
   loose edges and use 1 for freely moving tips. Unpainted areas follow the rig.
   UV splits of the same Blender vertex move together. Weld seams that should
   stay connected.
4. Optionally paint **KN_Body** above 0.5 on nearby body surfaces under the
   cloth. Each moving point gets a local contact plane based on its nearest
   painted, fully skinned body vertex. Test extreme poses for clipping. The
   solver has no self-collision or full mesh collision.
5. Use 30 fps for roster assets and name armature Actions for the graphics
   slots in `src/creature_models.c`. Include `Idle`, `Walk`, `Run` and `Grab`
   for a movement and pickup test. A file without Actions exports one static
   Idle pose for checking the fit. Missing actions can fall back to sprites.

Run from the project root. Substitute the actual file and object names. Repeat
`--garment` for each extra skinned piece, including separate head or hand meshes.

```sh
blender -b wizard.blend --python-exit-code 1 -P tools/export_creature_model.py -- \
    --high-detail --name wizard --height 590 --object Body \
    --garment Robe --garment Cape --out out/preview/fxdata/models
```

The command writes `wizard.knm` and `wizard.png` in the preview directory.
Use the matching creature code and height from `tools/nexus_creatures/roster.py`.
One subtile is 256 map units. The body supplies the height reference unless
`--ref OBJECT` selects another mesh. Test the pair in an isolated game copy
under `fxdata/models`. Existing KNCRMD01 and KNCRMD02 assets load unchanged.
Omit `--high-detail` for the original single-mesh skeletal export.

## Detail and cost

The renderer estimates height on screen using zoom in Keeper view and distance
in possession. These defaults apply to a three-level export.

| Projected height | Triangle target | Cloth constraint passes per step |
| --- | ---: | ---: |
| 240 px or more | up to 131,072 | 4 |
| 80 to under 240 px | 12,000 | 1 |
| Below 80 px | 2,500 | 0 |

Set `--faces 60000 --lod-faces 10000,2000` to lower the targets. The exporter
skips redundant levels. Each level permits 65,535 vertices after UV splitting,
8,192 moving cloth points and 65,536 edges involving moving points. Keep the
simulation area small. The shared rig supports 256 bones and 32 clips.

Each world view budgets 200,000 triangles for levels above the coarsest one,
in draw order. The renderer steps down further as its 64 MiB polygon pool fills.
It can use the original sprite if no level fits. These limits do not guarantee a
particular frame rate. Held creatures and bed poses use skinning alone.

Cloth uses gravity, damped inertia, animated edge lengths and a bounded offset
from the skinned pose. It runs at 60 Hz with at most four steps per draw and
64 cached instances. Replacing a creature, switching simulated meshes, a large
teleport or a gap over 250 ms resets motion. Cloth state stays local to rendering.

## KNCRMD03 layout

Values are little-endian. The 48-byte header contains the eight-byte magic,
four uint16 fields (level count, height, bone count, clip count) and a 32-byte
zero-terminated texture filename. One to three levels follow in decreasing
triangle count. Each level contains these contiguous arrays in order.

1. Two uint32 counts for vertices and triangles.
2. Per vertex, three int16 coordinates in sixteenths of a map unit and two uint16 UVs.
3. Per vertex, four uint8 bone indices then four uint8 weights summing to 255.
4. Per triangle, three uint16 vertex indices.
5. Per vertex, uint16 seam leader, uint8 freedom and uint16 contact index
   (65535 for no contact).

All clip headers follow the last level. Each has a 16-byte name, uint16 frame
count, uint8 fps and uint8 flags (bit 0 loops). Finally each clip stores
row-major 3 × 4 float32 skinning matrices in frame and bone order.

## Regression checks on Linux

After building `out/native/keeperfx`, run the following from the project root.
The Blender test creates its own rig, shape key, two materials and weighted cape.
The C check loads each model through Rust and poses every clip at every level.

```sh
check=$(mktemp -d)
rustc -D warnings --edition=2021 --test src/kfx/rust/lib.rs -o "$check/unit"
"$check/unit"
blender --factory-startup -b -t 2 -noaudio --python-exit-code 1 \
    -P tests/creature_lods.py -- "$check"
cc -std=gnu11 -DBFDEBUG_LEVEL=0 -DDEBUG=0 -Isrc -Ideps/centitoml -Ideps/glad/include \
    -ffunction-sections -fdata-sections -c src/creature_models.c -o "$check/pose.o"
cc -std=gnu11 -Isrc -Ideps/centitoml -Wl,--gc-sections tests/creature_mesh_abi.c \
    "$check/pose.o" out/native/libkfx_rust.a -ldl -lpthread -lm -o "$check/abi"
"$check/abi" "$check/cloth_test.knm" out/stock-run/fxdata/models/*.knm
```
