# Graveyard preview

Run `./tools/play-graveyard.sh` from the KeeperNexus root. Four extra imps join the eight in the sandbox. Watch them collect five archers from the west corridor and five thieves from the south.

[Graveyard](preview/room.png) · [Occupied graves](preview/close.png) · [Lowered walls](preview/cutaway.png) · [Blender study](studio.png) · [Reference](../room-references/11-graveyard.png)

## Burials

The 5×5 room has 25 spaces. Once an imp lays a body to rest, the plot’s carved moth glows mint green and wisps rise from the stone. They fade when the last body in that plot finishes decomposing. Each body takes 300 turns. The tenth raises a vampire under the normal game rules.

The room uses the same solid footprints for drawing and movement. Imps can pass between the headstones and around the chest tombs. The central mausoleum occupies a full slab. Short iron fences leave a gap in the middle of each approach. Delivery and vampire placement use the creature’s movement radius to find clear ground beside the grave markers.

## Art and rebuild

The [Blender scene](Graveyard.blend) includes intact and broken moth stones, chest tombs, a mausoleum, iron railings and candle niches. Diamonds carry the keeper’s colour. The [four material sets](pbr/) cover loam, framed plots, ledger stones and masonry. Each has base colour, tangent-space normals and packed ambient occlusion, roughness and metallic maps.

The preview uses the Corridor executable with its own data directory and profile. Close the preview before staging. Save any manual Blender edits separately before rebuilding the scene.

```sh
tools/graveyard/build.sh
cmake --build out/corridor/build --target keeperfx -j4
python3 tools/graveyard/stage.py
python3 tools/graveyard/check.py
./tools/play-graveyard.sh
```
