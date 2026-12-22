# Casino preview

Run `./tools/play-casino.sh` from the KeeperNexus root. A dark mistress, an orc and a troll start in a 5×5 Casino beside the heart. A claimed yard to the east, reached by a short corridor, holds a walled 4×3 Casino with walls on three sides. The Casino is also available to build in this sandbox.

[Casino](preview/casino.png) · [Fan arch wall](preview/fan-arch-wall.png) · [Gaming table](preview/gaming-table.png) · [Roulette turning](preview/roulette-turning.png) · [Payout chest, generous](preview/payout-chest-generous.png) · [Payout chest, house edge](preview/payout-chest-house-edge.png) · [Blender study](studio.png) · [Reference](../room-references/25-casino.png)

## Look

The floor is polished bottle-green and jet marble in a four-by-four checker with pale veining. A gilt band of raised ruby and ivory diamonds runs along the room's open edges. On the inner slabs beside the centre, a gold eight-spoke wheel mosaic with ruby studs surrounds a cut ruby hub.

The owner's walls carry jet stone between gem-set end piers. A gold scalloped arch of three lobes, filled with fan tracery, stands over pleated green velvet with a scalloped valance. Twin ruby glass sconces glow either side.

A grand gaming table fills the centre slab when the room surrounds it on all four sides. It has a carved hardwood body with gold trim, ruby gems and green velvet swags, and a green felt layout with gold marks. The roulette wheel at its west end turns on game time, so it stops while the game is paused. Where the centre slab touches the room's edge, a dice table stands there instead.

Miniature dice tables with two ivory dice stand on the inner slabs diagonal to the centre, with a green velvet high stool either side. Along straight walls, pairs of stools and dice tables alternate, with every third slab left clear. Coin urns fill walled inside corners. Gold diamonds carry the owner's colour.

## Payout chest

The brass payout chest replaces the old payout adjuster. It stands at the room's open edge, one subtile along from the opening, facing into the room. While the Casino pays generously, its coin drawer stands open, heaped with gold. While the house keeps an edge, the drawer is shut and padlocked. Clicking the chest toggles the setting, as before. Creatures can walk through the chest, as they could through the old adjuster.

## Gameplay

Gameplay is unchanged. Gamblers still wander to random free spots in the room. The furniture blocks its subtiles: the gaming table takes its whole slab, and each dice table with stools takes a row of three.

## Art and rebuild

The [Blender scene](Casino.blend) holds the wall, low course, gaming table, roulette wheel, dice table, stool, both payout chests and the coin urn. The [four material sets](pbr/) are checker, border, wheel mosaic and the casino atlas. They load after the Tavern sets, and only when those load. Without them the Casino falls back to the older Dungeon Keeper 2 pieces.

The kit draws its floor through the first Casino material layer and its meshes through the second, both tagged with bit 7. The renderer gives that floor layer slab-wide UVs rather than the plain UVs it gives the Dungeon Keeper 2 layers.

```sh
tools/casino/build.sh
cmake --build out/corridor/build --target keeperfx -j4
python3 tools/casino/stage.py
(cd tools/casino && python3 check.py)
./tools/play-casino.sh
```

`out/corridor/casino-qa/play.sh <tag>` runs the preview offscreen with a test hook. `X`, `Y` and `ZOOM` place the camera, and `SHOTS` takes a comma list of turns to capture. `HOUSE=<room>` switches that Casino to the house edge from turn 20, and the log prints each Casino's payout position. At very close zoom the engine cuts walls away, so judge walls at `ZOOM=16000` or further out.

Each staging run keeps the previous preview in `out/corridor/casino-previous-*`. Each copy is about 2 GB, so delete old copies when you no longer need them.
