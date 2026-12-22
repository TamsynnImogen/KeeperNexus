# Spirit Chamber preview

Run `./tools/play-spirit.sh` from the KeeperNexus root. A sorceror, a dark mistress and a skeleton start in a 5×5 Spirit Chamber beside the heart. A claimed yard to the east, reached by a short corridor, holds a walled 4×3 Chamber with walls on three sides. The Spirit Chamber is also available to build in this sandbox.

[Chamber](preview/chamber.png) · [Walled Chamber](preview/walled-chamber.png) · [Soul lantern](preview/soul-lantern.png) · [Rings turning](preview/rings-turning.png) · [Bier and urn](preview/bier-and-urn.png) · [Blender study](studio.png) · [Reference](../room-references/23-spirit-chamber.png)

## Look

The floor is blue-black polished stone set as two-tone rhombi with fine veining. A slate band inlaid with a silver thread and a crescent moon runs along the room's open edges. Under the lantern, the centre slab carries a silver ring of eight moon phases round a pale cold light that slowly brightens and dims.

The owner's walls carry dusk stone panels with three slender fluted piers and two keyhole niches. Each niche holds a capped urn of frosted glass with a wisp inside. Stone biers draped with a pearl shroud and tall faceted blue glass soul urns alternate along straight walls, with every third slab left clear. A cluster of white candles stands in each walled inside corner, and the flames flicker.

The silver armillary soul lantern stands on the centre slab's middle subtile. Three tall swept vanes rise from a stepped plinth. Between them, three silver rings turn slowly about the axle, and a pearl-white wisp floats and spins at their centre. The motion runs on game time, so it stops while the game is paused.

Gameplay is unchanged. The Chamber stores corpses, and your creatures standing in it absorb them for experience. Only the lantern's subtile is blocked to walking.

## Art and rebuild

The [Blender scene](Spirit.blend) holds the wall, low course, lantern, rings, wisp, bier, soul urn and candles. The engine turns the rings and the wisp about the vertical axis (`queue_turned_prop`). The [four material sets](pbr/) are rhombi, border, moon disc and the spirit atlas. They load after the Beast Den sets, and only when those load.

The engine sorts prop triangles without a full depth buffer, so the models avoid surfaces that lie flush on hidden faces. The bier's shroud is its top course, not a sheet laid on the stone.

```sh
tools/spirit/build.sh
cmake --build out/corridor/build --target keeperfx -j4
python3 tools/spirit/stage.py
(cd tools/spirit && python3 check.py)
./tools/play-spirit.sh
```

`out/corridor/spirit-qa/play.sh <tag>` runs the preview offscreen with a test hook. `X`, `Y` and `ZOOM` place the camera, and `SHOTS` takes a comma list of turns to capture.

Each staging run keeps the previous preview in `out/corridor/spirit-previous-*`. Each copy is about 2 GB, so delete old copies when you no longer need them.
