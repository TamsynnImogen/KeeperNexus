# Beast Den preview

Run `./tools/play-den.sh` from the KeeperNexus root. A spider, a hell hound and a bug start in a 5×5 Beast Den beside the heart. A claimed yard to the east, reached by a short corridor, holds a walled 4×3 Den with den walls on three sides. The Beast Den is also available to build in this sandbox.

[Den](preview/den.png) · [Recruit arriving](preview/burrow-arrival.png) · [Burrow sequence](preview/burrow-sequence.png) · [Log edge](preview/log-edge.png) · [Walled Den](preview/walled-den.png) · [Blender study](studio.png) · [Reference](../room-references/22-beast-den.png)

## Look

The floor is soft packed umber dirt with pebbles and claw scuffs. A sunken split log, with moss creeping out from it, runs along the room's open edges, and a lashed stake marks each outer corner. About one slab in five is a moss sleeping hollow pressed with a huge paw print.

The owner's walls carry rough black basalt panels with a band of stout timber bars held by wide bone clamps, claw scratches and tufts of moss. A long rock drinking trough and a rope-wound scratching post alternate along straight walls, with every third slab left clear. A hollow stump nest lined with shaggy fur fills each walled inside corner.

## The burrow

Den recruits come from their own pit, so they arrive up a burrow in the middle of the room instead of through a gate. The mouth is the room's central subtile, one step down, ringed by low basalt stones and a lower jaw of ivory teeth, with roots hanging into the dark. Four great iron-banded tusks curl in over it from boulders in the corner subtiles, cut with gold diamonds and claw runes in the owner's colour. A heavy two-leaf timber hatch with iron straps, a bone clamp and a ring latch covers the mouth. Eyes glint in the owner's colour at the bottom of the shaft.

A recruit appears at the bottom of the shaft. The hatch flies open, the beast climbs out, and the hatch drops shut behind it. Only arriving and departing creatures may step into the mouth, the same rule the Portal's gateway uses. Nothing else can walk, sleep or be dropped there. The four sides of the centre slab stay open, and the tusk boulders block the corners. The burrow follows the room's centre as the Den grows or shrinks. It needs the centre to fall on the middle of a slab; otherwise recruits arrive on the open floor, as before.

Beasts keep their own beds. The kit does not change how they choose a spot, except that no bed is placed in the burrow or on a tusk boulder, trough, post or nest.

## Art and rebuild

The [Blender scene](Den.blend) holds the den wall, low course, burrow, hatch leaf, nest, trough, scratching post and stake. The engine swings the hatch leaves about their hinges (`queue_hinged_prop`). The burrow's recess and passage rule are in `room_mesh.c` (`den_burrow_at`, `process_nexus_den`). The [four material sets](pbr/) are dirt, log edge, moss hollow and the den atlas. They load after the Arena sets, and only when those load.

```sh
tools/den/build.sh
cmake --build out/corridor/build --target keeperfx -j4
python3 tools/den/stage.py
(cd tools/den && python3 check.py)
./tools/play-den.sh
```

`out/corridor/den-qa/play.sh <tag>` runs the preview offscreen with a test hook. `RECRUIT=<turn>` brings a recruit up the main Den's burrow through the game's own arrival code (`RMODEL`, default `HELL_HOUND`; `RECRUITN` and `RECRUITGAP` for more). `PRISONER=<turn>` with `PMODEL`, `PX` and `PY` drops a hero creature at a subtile. `SHOTS` takes a comma list of turns to capture.

Each staging run keeps the previous preview in `out/corridor/den-previous-*`. Each copy is about 2 GB, so delete old copies when you no longer need them.
