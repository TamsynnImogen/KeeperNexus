# Lair preview

Launch `./tools/play-lair.sh` from the project root. The sandbox camera moves to the Lair on turn 45. The room starts with a Demon Spawn, Bile Demon, Dark Mistress and Dragon. Give them time to choose their sleeping spots.

[Occupied room](preview/room.png) · [Diagonal view](preview/diagonal.png) · [Floor detail](preview/floor.png) · [Blender render](studio.png) · [Reference](../room-references/14-lair.png)

The room kit contains two curtained alcoves, a stone pier, a lantern table and inlaid border trim. The floor uses worn walnut with occasional crescent-patterned rugs. All three [material sets](pbr/) include base colour, tangent-space normals and packed occlusion, roughness and metallic maps. The sculpted fittings carry the room owner's diamond colour.

The walls and lantern tables reserve the outer strip of the adjacent slab. The centre stays available for creature lairs. The game assigns beds from the existing `creature-lairs.dat` and `creature-lairs.ktx2` pack. There are no bed meshes in this kit.

## Rebuild

Use the existing Corridor engine build, installed stock game and preceding room kits. Save any manual Blender edits separately. The scripts regenerate [Lair.blend](Lair.blend), the render, meshes and maps. Close the preview before staging. The previous runtime is retained under `out/corridor/lair-previous-*/runtime`.

```sh
tools/lair/build.sh
cmake --build out/corridor/build --target keeperfx -j4
python3 tools/lair/stage.py
python3 tools/lair/check.py
./tools/play-lair.sh
```
