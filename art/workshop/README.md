# Workshop preview

Run `./tools/play-workshop.sh` from the KeeperNexus root. The camera pans to a 5×5 Workshop on turn 45. Four trolls work at native equipment stations. In this sandbox only, the wooden door and alarm trap each take 420 manufacturing points so both kinds of crate appear quickly. Production uses the room’s normal capacity and the keeper’s real inventory.

[Room](preview/room.png) · [Furnace detail](preview/furnace.png) · [Close view](preview/close.png) · [Lowered walls](preview/cutaway.png) · [Blender study](studio.png) · [Reference](../room-references/08-workshop.png)

## Equipment and materials

The [Blender scene](Workshop.blend) contains eight parts. Fireboxes, tool benches and their copper pipes fit inside the outer row of reinforced walls. The low wall section keeps the pipe visible when the walls are lowered. Banded stone piers frame the room. Ownership diamonds on the equipment and walls use the keeper’s colour.

The four corner anvils and nine interior machines come from the Workshop slab layout. Interior machines alternate between bellows forges and anvils. The strike sparks follow the workers’ swing animations. Vents and paving are walkable. Workstations, wall bays and stored boxes have solid footprints.

Completed traps use open crates of gears. Doors use closed, banded crates. Picking stock for construction frees the corresponding space. Manufacturing skips wall furniture and occupied worker positions when placing new stock.

The [four PBR sets](pbr/) cover flagstones, vent grilles, edge rails and the fittings atlas. Each includes base colour, tangent-space normals and packed occlusion, roughness and metallic maps. Emissive grilles and a local light illuminate each furnace.

## Rebuild

Close the Workshop preview before staging. Save any manual Blender edits separately before regenerating the scene. The preview uses the existing Corridor build with its own data directory and profile.

```sh
tools/workshop/build.sh
cmake --build out/corridor/build --target keeperfx -j4
python3 tools/workshop/stage.py
python3 tools/workshop/check.py
./tools/play-workshop.sh
```
