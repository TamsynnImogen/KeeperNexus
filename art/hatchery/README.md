# Hatchery preview

Run `./tools/play-hatchery.sh` from Keeper Nexus. The camera moves from the Heart to the 5 × 5 Hatchery on turn 45. The map starts with nine mature and three growing chickens. Try picking one up, dropping it back in the room or feeding a creature.

[Game view](preview/room.png) · [Cutaway walls](preview/cutaway.png) · [Flock and coop](preview/detail.png) · [Held chicken](preview/pickup.png) · [Blender render](studio.png) · [Reference](../room-references/13-hatchery.png)

The preview uses the installed `dk2_motherchick` model for all five food stages. The renderer selects idle, walk and grab clips and changes the model scale as food grows. These are ordinary food objects. The game still controls capacity, movement, pickup and consumption. Eggs on the shelves and in the baskets are decoration. The coop and ramp occupy a two-by-two area in the first suitable bay of a room with at least four slabs. Smaller rooms and tight corners keep a passage clear. The shelves, ladders, egg baskets, nests, troughs and gates share their placement with the collision map. The floor drains remain walkable. In cutaway mode the nesting boxes, lanterns and ladders fit the shortened walls. Their collision footprints stay the same.

The editable [Blender scene](Hatchery.blend) includes the nine exported parts and a floor sample. The game shades the native recessed floor directly. Each slab varies the orientation of the straw and cracked clay as a unit. The second [PBR set](pbr/) supplies oak, iron, slate, eggshell, hay and enamel. The red diamonds take their colour from the room owner.

## Rebuild

Use the existing Corridor engine build, stock game data and prior room kits. Close the preview before staging. The staging script keeps the previous preview under `out/corridor/hatchery-previous-*/runtime`.

```sh
tools/hatchery/build.sh
cmake --build out/corridor/build --target keeperfx -j4
python3 tools/hatchery/stage.py
python3 tools/hatchery/check.py
./tools/play-hatchery.sh
```

The build regenerates the Blender file, maps and packed geometry from the scripts in `tools/hatchery/`. Save manual Blender changes separately before rebuilding.
