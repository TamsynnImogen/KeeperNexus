# Treasure room

[Room view](preview/room.png) · [Front view](preview/front.png) · [All five hoards](preview/hoards.png) · [One pile as gold is spent](preview/tiers.png) · [Blender scene](Treasury.blend)

Run `./tools/play-treasury.sh` from the Keeper Nexus checkout. The sandbox starts at the Heart and moves the camera to a 5×5 treasure room on turn 45. The five piles hold 6,000 gold in total. The starting funds are separate. The two steel doors are the game's existing doors. Keeping the room enclosed lets it reach full efficiency.

The renderer reads the native hoard tier on each slab. These amounts assume the current 2,000 gold per hoard and five equal tiers. Room efficiency can limit the highest available tier.

| Gold in one pile | Appearance |
| ---: | --- |
| 1–400 | A leather purse |
| 401–800 | Two purses |
| 801–1,200 | A pyramid of stamped ingots |
| 1,201–1,600 | An open chest and a stack of bars |
| 1,601–2,000 | A larger open chest, bars and a purse |

Empty slabs have no pile or plinth. The scale counters beside the wall locks give way to new deposits. The brass borders follow the room edges. Reinforced walls facing a treasury of the same owner carry iron straps, vault wheels and team-coloured diamonds. The art follows the [room reference](../room-references/02-treasury.png) and uses two dedicated [PBR sets](pbr/).

The floor sheet aligns the normal map and occlusion with the eight individual stones on each slab. The second sheet covers the masonry, leather, walnut, iron, brass, gold and enamel. Both sets are packed into `treasury-pbr.ktx2`. The pile, loose pieces and plinth are scaled together to 75% of their original dimensions. The floor shader adds contact shading around occupied plinths and nearby walls.

## Rebuild

Use the existing [corridor build](../corridor/README.md), Heart and portal kits. Close the preview before staging it. Staging preserves an earlier installation in a backup directory.

```sh
tools/treasury/build.sh
cmake --build out/corridor/build --target keeperfx -j4
python3 tools/treasury/stage.py
python3 tools/treasury/check.py
```

The generator rebuilds the editable scene and [studio view](studio.png). To export edits to the ten original local meshes, keep their object names and run `blender -b --disable-autoexec art/treasury/Treasury.blend --python-exit-code 1 -P tools/treasury/export.py` in place of the build script. The visible studio objects share mesh data with the hidden source objects.

Only the treasury preview installs `nexus-treasury.dat`. Its map, player profile and modified art live under `out/corridor`. The normal game retains its original treasury assets and storage rules.
