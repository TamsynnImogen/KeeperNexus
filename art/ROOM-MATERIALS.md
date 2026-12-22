# Keeper Nexus room materials

Each original room has its own PBR textures. Keep the room’s material recipe, editable source, generated maps and runtime bundle together in its build workflow. Shared tools handle packing and lighting. Each room supplies its own surface colours, fine detail and material properties.

| Kit | Texture sets | Runtime file |
| --- | --- | --- |
| [Corridor](corridor/pbr/) | Seven sets for paving, edging, metalwork and wall crowns | `corridor-pbr.ktx2` |
| [Dungeon Heart](heart/pbr/) | Stone, metal, crystal and emission | `heart-pbr.ktx2` |
| [Portal](portal/pbr/) | Volcanic rock, brass and patinated bronze | `portal-pbr.ktx2` |
| [Treasury](treasury/pbr/) | Cut slate paving and a separate fittings atlas | `treasury-pbr.ktx2` |
| [Hatchery](hatchery/pbr/) | Straw and cracked clay, plus timber, slate, egg and metal fittings | `hatchery-pbr.ktx2` |
| [Lair](lair/pbr/) | Oiled walnut, quilted crescent rug and alcove materials | `lair-pbr.ktx2` |
| [Library](library/pbr/) | Veined slate, quill mosaic, braided inlay and book bindings | `library-pbr.ktx2` |
| [Training Room](training/pbr/) | End-grain oak, chalk circles, studded perimeter strip and practice equipment | `training-pbr.ktx2` |
| [Prison](prison/pbr/) | Worn slate, a grated sump, perimeter drainage and ironwork | `prison-pbr.ktx2` |
| [Torture Chamber](torture/pbr/) | Fired brick, lift inlay, brass lattice and patinated fittings | `torture-pbr.ktx2` |
| [Workshop](workshop/pbr/) | Worn flagstones, vent grilles, riveted edge rails and smithy equipment | `workshop-pbr.ktx2` |
| [Scavenger Room](scavenger/pbr/) | Porphyry paving, brass inlay, amethyst spiral and instrument fittings | `scavenger-pbr.ktx2` |
| [Temple](temple/pbr/) | Banded malachite, fluted marble, submerged tiles and shrine fittings | `temple-pbr.ktx2` |
| [Graveyard](graveyard/pbr/) | Mossy loam, framed plots, grave ledgers and weathered masonry | `graveyard-pbr.ktx2` |
| [Barracks](barracks/pbr/) | Basalt flags, birch parade boards with brass chevrons, a steel muster star and the armoury atlas | `barracks-pbr.ktx2` |
| [Bridges](bridges/pbr/) | Damp oak planks, beams and a brass-pinned junction; heat-crazed basalt voussoirs, iron joints and a steel keystone; shared fittings atlas | `bridges-pbr.ktx2` |
| [Guard Post](guardpost/pbr/) | Slate pavers, a battlemented edge band, the steel watchful-eye badge and the watch atlas (oak, teal cloth, bell bronze, embers) | `guardpost-pbr.ktx2` |
| [Alchemy Lab](alchemy/pbr/) | Sage ceramic tiles, a perforated copper drain edge, the amber glass grate and the glassworks atlas (hammered copper, brass, oak, chartreuse brew, peacock and amethyst glass, coals) | `alchemy-pbr.ktx2` |
| [Arena](arena/pbr/) | Raked fighting sand, a dressed stone kerb with gold keys, the chalk sun with iron studs, dark pit masonry with a terracotta course and the colosseum atlas (scarlet cloth, oak, red timber, bronze, gold) | `arena-pbr.ktx2` |
| [Beast Den](den/pbr/) | Packed umber dirt with pebbles and claw scuffs, a sunken split-log edge with creeping moss, a moss sleeping hollow pressed with a huge paw print and the den atlas (basalt, timber, ivory, bone, moss, fur, hide, trough water) | `den-pbr.ktx2` |
| [Spirit Chamber](spirit/pbr/) | Blue-black polished rhombi with fine veining, a slate border inlaid with a silver thread and crescent moons, a silver ring of moon phases round a pale cold light and the spirit atlas (dusk stone, silver, frosted glass, spectral wisp, pearl shroud, blue crystal, candle wax and flame) | `spirit-pbr.ktx2` |
| [Tavern](tavern/pbr/) | Russet oak boards laid in herringbone, a riveted copper sill over round plank ends, a slate inset with a brass octagon and barley sheaf and the tavern atlas (dark stone, russet and light oak, iron, copper, brass, gold, red brick, green cloth, lamp glow, fire, bread and roast) | `tavern-pbr.ktx2` |
| [Casino](casino/pbr/) | Polished bottle-green and jet marble checker, a gilt border of raised ruby and ivory diamonds, an eight-spoke gold wheel mosaic with a cut ruby hub and the casino atlas (jet stone, carved hardwood, brass, gold, ruby glass, green velvet and felt, ivory and roulette pockets) | `casino-pbr.ktx2` |

For new kits, put the maps in `art/<room>/pbr/`. Use 512 × 512 sRGB base colour, linear tangent-space normal and linear ORM maps. Pack ambient occlusion in red, roughness in green and metallic in blue. Keep animated team colours separate from albedo.

The [Portal recipe](../tools/portal/materials.py) and [Treasury recipe](../tools/treasury/materials.py) use the [Blender utilities](../tools/room_pbr.py). Register new sets in [the staging helper](../tools/room_pbr_stage.py), assign compatible array positions in the OpenGL loader and shader, and compare the staged layers with the source maps. Test the room in isolation and alongside the earlier kits. Keep the installed game assets intact.

## Decoration placement

Treat room decorations as solid by default. Reserve their footprints in the shared room layout in `src/room_mesh.c` and use that layout when drawing them. Keep occupancy independent of camera rotation, visibility and cutaway mode. Leave flat floor finishes such as inlays and rugs walkable. Verify that room edits move collision along with the furniture, food spawns outside the footprint and creatures can reach their beds.
