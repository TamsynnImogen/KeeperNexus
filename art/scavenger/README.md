# Scavenger Room preview

Run `./tools/play-scavenger.sh` from the KeeperNexus root. The camera moves to the 5×5 room on turn 45. Four Hell Hounds start inside. Watch the spiral and bowls brighten as they work and the keeper pay 16 gold per hound at each pay interval.

[Room](preview/room.png) · [Instruments](preview/close.png) · [Lowered walls](preview/cutaway.png) · [Blender study](studio.png) · [Reference](../room-references/09-scavenger-room.png)

## Hell Hounds

The sandbox puts six additional Hell Hounds into the creature pool so the room can attract them. The preview sets their primary job to `SCAVENGE` and reduces their scavenging requirement from 22,000 to 1,200. Recruitment uses the game’s usual scavenging logic. The installed configuration retains `SEEK_THE_ENEMY` and the original cost and requirement.

## Instruments and materials

The [Blender scene](Scavenger.blend) contains seven parts. Paired brass horns are set into the reinforced walls. A cutaway course and carved piers retain the scrollwork when walls are lowered. The horn plinth and two chime frames occupy three subtiles each. The amethyst bowls and velvet stools each occupy one. The centre spiral and its approach remain walkable in the 5×5 layout. A compact 3×3 room uses a single central horn plinth.

The [four PBR sets](pbr/) cover porphyry paving, brass inlay, the spiral and instrument fittings. Each has base colour, tangent-space normal and packed occlusion, roughness and metallic maps. The shader adds the keeper’s colours to the diamonds and animates the wall waves, spiral and bowl surfaces.

## Rebuild

Close the preview before staging. Save manual edits to the Blender scene separately before regenerating it. The preview shares the Corridor executable and keeps its own data and profile.

```sh
tools/scavenger/build.sh
cmake --build out/corridor/build --target keeperfx -j4
python3 tools/scavenger/stage.py
python3 tools/scavenger/check.py
./tools/play-scavenger.sh
```
