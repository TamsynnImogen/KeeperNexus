# Library preview

Run `./tools/play-library.sh` from the KeeperNexus root. The camera moves to the 5×5 Library on turn 45. Three sorcerers use the normal sandbox research queue. The first projects unlock rooms, followed by spells. Both leave leather-bound books in the Library. Watch for gold and blue sparks over the new pile when a project finishes.

[In game](preview/room.png) · [Lowered walls](preview/cutaway.png) · [Completed research](preview/completion.png) · [Spell research test](preview/folios.png) · [Blender study](studio.png) · [Reference](../room-references/03-library.png)

The [Blender scene](Library.blend) contains arched bookcases, a lamp niche, a short case for lowered walls, a pier, a writing desk with stool, a celestial globe and three sizes of book pile. The [four material sets](pbr/) cover veined slate, the central feather mosaic, woven edge inlay and the fittings atlas. Each has base colour, tangent-space normals and an occlusion, roughness and metallic map. The renderer tints the split diamonds for the owner.

Shelves reserve the outer row against reinforced walls. Each complete 3×3 study area can hold a desk or globe. Neighbouring study areas can share their outer slabs. Desks reserve three subtiles and one more for the stool. A globe reserves its centre. The inlay and mosaic remain walkable. Lowering the walls leaves collision unchanged.

## Research clutter

New piles favour alcoves along the walls. Room projects start stacks of three books, and spells start stacks of four. Once a 5×5 Library holds five piles from room projects, subsequent room projects grow the shortest pile up to six books. Spells can raise the limit to thirteen piles in this room. The limits scale with area. Each pile blocks one subtile. The centre mosaic, study furniture, occupied sites and narrow corners are excluded from new placements. When all available piles are full, research still completes.

Lamp light falls across the slate from the shelf niches and desks. The completion effect uses the existing research timer and sound with an animated halo and depth-tested sparks. Researcher sparkles use the same soft glints.

## Rebuild

The preview uses the existing Corridor build and stock runtime. The build script regenerates the Blender scene, studio render, maps and mesh. Save any manual edits separately and close the Library preview before staging. Staging retains the preceding runtime under `out/corridor/library-previous-*/runtime`.

```sh
tools/library/build.sh
cmake --build out/corridor/build --target keeperfx -j4
python3 tools/library/stage.py
python3 tools/library/check.py
./tools/play-library.sh
```

The furnished, lowered-wall and spell test screenshots use accelerated research. The completion image shows the first natural room unlock. The launcher keeps normal research times.
