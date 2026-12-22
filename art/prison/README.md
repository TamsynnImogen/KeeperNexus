# Prison preview

Run `./tools/play-prison.sh` from the KeeperNexus root. The camera moves to a 5×5 prison on turn 45. The barbarian, archer, thief and monk are enemy heroes assigned the normal captivity job. Hunger, food, escape and skeleton conversion follow KeeperFX rules. The preview has its own game data and player profile.

[In game](preview/room.png) · [Close view](preview/close.png) · [Lowered walls](preview/cutaway.png) · [Blender study](studio.png) · [Reference](../room-references/04-prison.png)

## Cell layout

Each prison slab surrounded by eight slabs of the same room belongs to the cage. The iron bars occupy the first row of subtiles outside that area. A 3×3 prison therefore has a clear central slab. Prison capacity still depends on size and efficiency. Smaller rooms use the native perimeter bar locations.

Sliding grilles open as creatures approach and leave access for workers. The fixed bars, piers, pallet and pail have solid footprints. The hatch and channels are walkable. The renderer and navigation use the same layout, including with lowered walls. Large cells can fit two straw pallets and two water pails in opposite corners. These are scenery. Prisoners still need food.

The [Blender scene](Prison.blend) contains twelve mesh parts. The [four PBR sets](pbr/) cover slate and loose straw, the sump, the drainage strip and the fittings atlas. Each includes base colour, tangent-space normals and packed occlusion, roughness and metallic channels. Split diamonds on masonry and gates use the owner's colour. Wall lanterns use emissive glass and local lights.

## Rebuild

Use the existing Corridor build and stock runtime. Save manual Blender edits separately before regenerating the scene and close the Prison preview before staging.

```sh
tools/prison/build.sh
cmake --build out/corridor/build --target keeperfx -j4
python3 tools/prison/stage.py
python3 tools/prison/check.py
./tools/play-prison.sh
```
