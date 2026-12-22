# Tavern preview

Run `./tools/play-tavern.sh` from the KeeperNexus root. A troll, a bile demon and an orc start in a 5×5 Tavern beside the heart. A claimed yard to the east, reached by a short corridor, holds a walled 4×3 Tavern with walls on three sides. The Tavern is also available to build in this sandbox.

[Tavern](preview/tavern.png) · [Walled Tavern](preview/walled-tavern.png) · [Keg hatch wall](preview/keg-hatch-wall.png) · [Oven and table](preview/oven-and-table.png) · [Blender study](studio.png) · [Reference](../room-references/24-tavern.png)

## Look

The floor is russet oak laid in herringbone. A riveted copper sill over a row of round plank ends runs along the room's open edges. On the inner slabs beside the oven, dark slate insets carry a brass octagon round a tied barley sheaf.

The owner's walls carry irregular coursed stone between capped end piers, round an arched serving hatch. Each hatch is lined with dark oak panelling that follows the arch. Three barrels lie in it on timber chocks, their heads to the room. Each has bulging two-tone staves, heavy iron hoops, a staved head with the owner's diamond and a brass tap. Below them runs a corbelled oak ledge with mugs, a bottle and a loaf, a green cloth and two caged amber lanterns on scrolled brackets. Long plank benches and racks of three kegs alternate along straight walls, with every third slab left clear. A basket of loaves and a tied flour sack stand in each walled inside corner.

A big beehive bread oven fills the centre slab: brick courses over dark mortar on a ring of plinth stones, a stone arch round a glowing fire with loaves in it, a riveted copper flue, a bread peel and a pyramid of logs. It only stands where the room surrounds the centre slab on all four sides, so it never cuts a narrow room in two. Round oak dining tables with four stools, laid with a roast, bread, cheese, a copper jug, a candle, greens and mugs, stand on the inner slabs diagonal to it. Lamps and the fire flicker. Gold diamonds on the furniture carry the owner's colour.

## Gameplay

The Tavern no longer grows chickens. It keeps a store of meals instead: one per slab, scaled by efficiency, so a 5×5 Tavern holds about 20 and a 4×3 one about 10. Its capacity in the room panel is that store.

* **Meals.** A hungry creature eats at a stocked Tavern before it goes to a Hatchery, even when the player has no Hatchery. Each meal uses one meal from the store, fills hunger like one chicken and cheers the creature more. When every Tavern is empty, creatures eat at the Hatchery as before.
* **Restocking.** Once a Tavern is half empty, workers fetch mature chickens from the Hatchery, a few at a time, until it is full again. Each worker bags a chicken, drags the sack to the nearest Tavern with room and adds one meal. A sack that is dropped on the way, for example when the worker is picked up, spills back into a live chicken.
* **The spit.** Drop a prisoner (an enemy creature or worker held in the hand) into your Tavern and it walks to the mouth of the bread oven and is roasted. After about six seconds it is gone, with no corpse, and the Tavern gains 4 meals plus one for every two experience levels, up to its capacity. Without an oven, in a Tavern too small for one, the prisoner is roasted at the room's centre.

The furniture blocks its subtiles. The oven takes its whole slab. Each table and its stools take the middle subtile of the slab and the four beside it, leaving the corners free.

The rules are in `src/nexus_tavern.c`. The Tavern has the new room role `ROOM_ROLE_TAVERN`, the roast is job 26 `TAVERN_ROAST`, the sack is object 198 `NEXUS_TAVERN_SUPPLIES`, and states 156 to 160 cover the workers, diners and spit.

## Art and rebuild

The [Blender scene](Tavern.blend) holds the wall, low course, oven, table with stools, bench, keg rack and bread basket with its sack. The mesh file is larger than the other kits', so its loader buffer is 512 KB. The [four material sets](pbr/) are herringbone, sill, barley inset and the tavern atlas. They load after the Spirit Chamber sets, and only when those load. Without them the Tavern falls back to the older WFTO table and oven.

```sh
tools/tavern/build.sh
cmake --build out/corridor/build --target keeperfx -j4
python3 tools/tavern/stage.py
(cd tools/tavern && python3 check.py)
./tools/play-tavern.sh
```

`out/corridor/tavern-qa/play.sh <tag>` runs the preview offscreen with a test hook. `X`, `Y` and `ZOOM` place the camera, and `SHOTS` takes a comma list of turns to capture. At very close zoom the engine cuts walls away, so judge walls at `ZOOM=16000` or further out.

Each staging run keeps the previous preview in `out/corridor/tavern-previous-*`. Each copy is about 2 GB, so delete old copies when you no longer need them.
