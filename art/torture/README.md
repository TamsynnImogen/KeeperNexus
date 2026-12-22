# Torture Chamber preview

Run `./tools/play-torture.sh` from the KeeperNexus root. After the opening camera move, four enemy heroes walk to separate stations in a 5×5 chamber. This preview uses its own game data and player profile.

[Watch the lifts](preview/lift.mp4) · [Room](preview/room.png) · [Lowered walls](preview/cutaway.png) · [Blender study](studio.png) · [Reference](../room-references/05-torture-chamber.png)

## How a station works

KeeperFX reserves a station as the creature approaches. Once it arrives and turns into position, the creature rises slightly and stays centred. The round tile drops down a lined shaft. The tile returns carrying the temporary device, and the creature settles onto it. The sequence lasts 66 game turns, about 3.3 seconds at the preview's default speed. The clock follows the game across camera changes and pauses. Removing the occupant resets the tile immediately.

Each of the nine interior stations uses a native `TORTURER` object. Job selection, capacity, damage and conversion use the existing rules. The renderer references the installed `WftoTorture` prop for every occupant. Creature-specific models and poses are still to come. The temporary prop's height and scale are paired in `chamber_lift` and `queue_chamber_details` in `src/engine_render.c`.

The [Blender scene](Torture.blend) contains eight original parts. The chain and wheel bays alternate with caged lanterns along reinforced walls. Wall strips, benches and corner coal baskets have solid footprints. Lift centres remain accessible for the native jobs. The [four PBR sets](pbr/) cover brick, circular inlay, perimeter lattice and fittings, each with base colour, normal and packed occlusion, roughness and metallic maps. Ownership diamonds take the keeper's colour.

## Rebuild

Use the existing Corridor build and stock runtime. Close the preview before staging. Save any manual Blender changes separately before regenerating the scene.

```sh
tools/torture/build.sh
cmake --build out/corridor/build --target keeperfx -j4
python3 tools/torture/stage.py
python3 tools/torture/check.py
./tools/play-torture.sh
```
