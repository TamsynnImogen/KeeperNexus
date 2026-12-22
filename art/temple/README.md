# Temple preview

Run `./tools/play-temple.sh` from the KeeperNexus root. The camera moves to a 5×5 Temple on turn 45. Four monks start on the dry perimeter. This preview sets their primary job to `TEMPLE_PRAY`. The installed monks retain `RESEARCH`.

[Temple](preview/room.png) · [Fountains](preview/close.png) · [Lowered walls](preview/cutaway.png) · [Ritual research](preview/research.png) · [Blender study](studio.png) · [Reference](../room-references/10-temple.png)

## Prayer and offerings

Drop a creature on clear green paving for prayer. **Dropping a creature into the water sacrifices it.** The preview uses the normal sacrifice rules and ritual research. Open the Rituals tab to see the monks’ progress.

The sandbox map generator selects the native Temple floor columns according to the neighbouring slabs. The central nine slabs have 81 sacrificial subtiles. The other sixteen slabs provide the dry border and four inner pillars. The renderer reads the same sacrificial surface flag as the drop check and joins adjacent water tiles. Moving light plays over the submerged mosaic and the trident brightens when the Temple is staffed.

## Art and placement

The [Blender scene](Temple.blend) includes twin fountains, an offering alcove and table, a lowered wall course, fluted pillars, ivory votives, octagonal fonts and hanging censers. The [four material sets](pbr/) each have base colour, tangent-space normals and packed ambient occlusion, roughness and metallic maps. Diamonds use the keeper’s colour.

The offering table and wall behind it share one outer row. Votives occupy open corners. Where two reinforced walls meet, the wall reliefs leave the prayer aisle clear. The floor remains open for summoning and sacrifice in the pool.

## Rebuild

Close the preview before staging. Save any manual edits separately before regenerating the Blender scene. The preview shares the Corridor executable and uses its own data directory and profile.

```sh
tools/temple/build.sh
cmake --build out/corridor/build --target keeperfx -j4
python3 tools/temple/stage.py
python3 tools/temple/check.py
./tools/play-temple.sh
```
