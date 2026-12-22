# Bridges

Original oak and basalt bridge kits made from the
[wooden](../room-references/15a-wooden-bridge.png) and
[stone](../room-references/15b-stone-bridge.png) reference sheets.
They replace the WFTO meshes from `bridge-kits.dat` in the game.

- **Oak** bridges cross water and blood. Each exposed edge carries a rail of
  lashed X-braces between basalt anchor piers with twin lanterns. A fascia and
  trestle legs sit underneath. A dead end ends in a roped bollard. A lone slab
  carries a mooring winch.
- **Basalt** bridges cross lava and toxic sludge. Each exposed edge carries a
  crenellated parapet with iron straps, an enamel boss, the owner's emblem and
  ember vents, over a segmental arch. A dead end ends in an iron-clad cutwater.
  A lone slab carries an ember beacon.
- Deck surfaces: plain planks or voussoirs on crossings; a side beam or an
  expansion joint along edges; and a brass-pinned junction or steel keystone
  on slabs with bridges on every side.

## Build

```sh
tools/bridges/build.sh                      # numpy maps → PhotoCraft finish → Blender → nexus-bridges.dat
python3 tools/bridges/stage.py              # isolated preview in out/corridor/bridges
(cd tools/bridges && python3 check.py)
tools/play-bridges.sh
```

The preview Sandbox has an oak cross over the water pool and a basalt causeway
with a 3x3 landing over the lava. It writes `map30000.wlb` so slabs surrounded
by other bridges keep the right material. Without that file the game guesses
water.

`nexus-bridges.dat` (`KNBRDG01`, up to 768 KB) holds six fitting shapes per
material, in `shape_edges` order, then the oak and basalt decks. The engine
draws the deck and fitting parts in `queue_bridge_slab`. It falls back to
`bridge-kits.dat` when the kit or `bridges-pbr.ktx2` is missing. The PBR sets
take array layers `u_casino_layers.y+156` to `+176`. They load only when the
Barracks sets are loaded.

The kit has also been installed into every room preview, so bridges built there
use it. Each staging run leaves an `out/corridor/bridges-previous-*` copy of
about 2 GB. Delete it once the new preview works.
