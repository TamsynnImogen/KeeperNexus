# Training Room preview

Run `./tools/play-training.sh` from the KeeperNexus root. On turn 45 the camera moves to a 5×5 training room with two orcs, a skeleton and a demonspawn. The room is available for building in this sandbox. Its runtime and player profile are separate from the stock game.

[In game](preview/room.png) · [Practice equipment](preview/close.png) · [Lowered walls](preview/cutaway.png) · [Blender study](studio.png) · [Reference](../room-references/06-training-room.png)

The [Blender scene](Training.blend) has eleven mesh parts. A straw dummy rocks on a stone footing, a shield and counterweight turn on a fixed axle, and a round straw target tips on its stand. They all use the native training post object. Their movement follows the trainee’s swing and the direction of impact. The game still handles experience, gold costs and partner practice.

A chalk circle marks each post. The centre subtile is solid, with four adjacent positions for practice. Reinforced walls reserve the outer row for leather padding and racks of practice swords. Racks go in alternating straight bays and stay clear of corners. Low walls retain the same footprint.

The [four PBR sets](pbr/) cover end-grain oak, worn chalk on the same oak, a stone and iron edge with lacquered trim, and the equipment atlas. Each includes base colour, a normal map and packed occlusion, roughness and metallic channels. Shields, chevrons, target rings and perimeter trim use the owner’s colour. Lanterns use emissive glass and warm local lights.

## Rebuild

The build uses Blender and the existing Corridor build directory. Save manual edits separately before regenerating the scene. Close the Training Room preview before staging a new copy.

```sh
tools/training/build.sh
cmake --build out/corridor/build --target keeperfx -j4
python3 tools/training/stage.py
python3 tools/training/check.py
./tools/play-training.sh
```
