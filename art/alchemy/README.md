# Alchemy Lab preview

Run `./tools/play-alchemy.sh` from the KeeperNexus root. A witch, a sorcerer and a wizard start in the corridors around a 5×5 Alchemy Lab. A claimed yard to the east holds a single lab slab, a 3×1 row and a walled 3×3 lab. The lab is also available to build in this sandbox.

[Brewing hall](preview/room.png) · [Inside corner](preview/inside-corner.png) · [Wall and rack](preview/close.png) · [Blender study](studio.png) · [Reference](../room-references/20-alchemy-lab.png)

## Layout

A hammered copper cauldron with a glowing chartreuse brew stands over coals on the centre slab. In a lab of nine slabs or more, it takes the centre subtile and its four neighbours. Otherwise it takes only the centre subtile. An amber glass grate lies beneath it and on every third inner slab. Labs of 25 slabs or more also get two mortars and two potion racks on the diagonals of the inner ring.

The owner's walls carry lab panels: basalt pilasters with gold split diamonds, a copper reflux coil, a green glass reservoir with a tap, and an arched niche of bottles. In the reserved row in front of a straight wall, still benches and potion racks alternate with open slabs. A mortar and pestle fills each walled inside corner. Wall furniture appears only while a wall stands behind it. Open approaches stay clear.

At an inside corner, the north or south panel runs into the corner. The east or west panel stops against its front face, so the two never intersect. The masonry behind the panels is drawn flat, and wall torches on lab slabs are hidden. Their light still shines. A perforated copper drain runs along every exposed edge of the sage tile floor, out to the first grout line. The bench runner and its books take the owner's colour.

## Art and rebuild

The [Blender scene](Alchemy.blend) contains the lab wall, low course, cauldron, still bench, potion rack, and mortar and pestle. The [four material sets](pbr/) cover the tile field, the drain edge, the grate and the glassworks atlas. Each set has a base colour, a tangent-space normal and packed ambient occlusion, roughness and metallic maps. The [PhotoCraft documents](textures/) hold an unsharp mask and a named vibrance adjustment over each generated base colour.

```sh
tools/alchemy/build.sh
cmake --build out/corridor/build --target keeperfx -j4
python3 tools/alchemy/stage.py
(cd tools/alchemy && python3 check.py)
./tools/play-alchemy.sh
```

In the walled 3×3 lab, the north wall uses lab wall slabs and the west wall uses fortified walls. The kit treats both the same. Each staging run keeps the previous preview in `out/corridor/alchemy-previous-*`. Each copy is about 2 GB, so delete old copies when you no longer need them.
