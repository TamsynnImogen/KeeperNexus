# Barracks preview

Run `./tools/play-barracks.sh` from the KeeperNexus root. Three maidens and a demonspawn start in the corridors around a 5×5 Barracks. The maidens report for barracks duty. The room is also available to build in this sandbox.

[Muster hall](preview/room.png) · [Wall and recruits](preview/close.png) · [Lowered walls](preview/cutaway.png) · [Blender study](studio.png) · [Reference](../room-references/12-barracks.png)

## Layout

A hexagonal command table with a relief terrain map and three small flags stands on the muster star at the centre of the room. It occupies the centre subtile and its four neighbours. Rooms of 25 slabs or more also get two company standards and two kit chests on the diagonals of the inner ring. Each takes only its centre subtile. Reinforced walls carry the forked company banner between two forged spear racks. In the reserved row in front of a straight wall, spear-and-shield racks and kit chests alternate. Corners and open approaches stay clear. Low walls retain the same footprint.

The room boundary is finished with birch parade boards and a brass chevron stripe. The boards face the nearest open or walled edge and meet in a mitre at the corners. The banners, shields, standards and command table carry the split diamond in the owner's colour. The rest of the fabric stays mustard yellow.

## Art and rebuild

The [Blender scene](Barracks.blend) contains the muster wall, low course, basalt pier, command table, standard, spear rack and kit chest. The [four material sets](pbr/) cover the slate field, the parade edge, the muster star and the armoury atlas. Each has a base colour, a tangent-space normal and packed ambient occlusion, roughness and metallic maps. The [PhotoCraft documents](textures/) hold the conventional colour layers: an unsharp mask and a named vibrance adjustment over each generated base colour. The build flattens them into the PBR base maps before Blender loads them.

The preview uses the Corridor executable with its own data directory and profile. Close the preview before staging. The build regenerates the Blender scene and PhotoCraft documents, so save any manual edits separately first.

```sh
tools/barracks/build.sh
cmake --build out/corridor/build --target keeperfx -j4
python3 tools/barracks/stage.py
(cd tools/barracks && python3 check.py)
./tools/play-barracks.sh
```

Each staging run keeps the previous preview in `out/corridor/barracks-previous-*`. Each copy is about 2 GB, so delete old copies when you no longer need them.
