# Arena preview

Run `./tools/play-arena.sh` from the KeeperNexus root. A troll, a demonspawn and a bile demon start in a 5×5 Arena beside the heart. A claimed yard to the east, reached by a short corridor, holds a second 5×5 Arena with gallery walls on three sides. The Arena is also available to build in this sandbox.

[Duel](preview/duel.png) · [Portcullis shut](preview/portcullis-shut.png) · [Trapdoor and ladder](preview/trapdoor-and-ladder.png) · [Trapdoor and portcullis in motion](preview/trapdoor-and-portcullis-sequence.png) · [Blender study](studio.png) · [Reference](../room-references/21-arena.png)

## How it plays

The engine code is in `src/room_arena.c`.

- **Always 5×5.** Placing an Arena lays a whole 5×5 block or nothing. The cursor refuses a spot that has a blocked slab, touches another of your Arenas (the two would merge), or that you cannot afford in full.
- **Two levels.** The outer ring is the walkway, and seats sit along its walls. The inner 3×3 is the pit, three steps down.
- **Trapdoor, ladder and portcullis.** The only way into the pit is in the middle of the west rim. Two cellar doors cover the shaft. They swing open onto the rim when a creature comes to the ladder or a duel is called, and close once the shaft is clear. An oak ladder goes down. A portcullis in a red timber frame gates the foot of the ladder. The winch cranks it up steadily, turning as it goes, and it falls faster and faster until it slams shut. While it is down, nothing can walk through. Before it drops for a duel, anyone else in the pit gets up to 15 seconds to climb out.
- **Duels.** Creatures sent to train wait at the edge of the rim, watching the pit. They do not pay or gain experience while waiting. Every so often the two who have waited longest go down the ladder to their marks. The portcullis drops and they fight. A fighter gives up at a quarter of its health. A blow that would kill a duellist knocks it out instead. The winner celebrates and the portcullis rises. Both fighters gain one and a half times the Training Room rate while fighting, and pay the usual training cost. Creatures below 60% health sit the next bout out.
- **Prisoners.** Any live enemy in the pit, such as a prisoner you drop in, keeps the portcullis shut. A duel in progress stops, and every creature of yours in the pit fights the enemy to the death. The enemy cannot be stunned and carried off. The portcullis rises when it dies. If you drop a prisoner into an empty pit, the gate stays shut and nobody can walk in. Drop a fighter in by hand.
- **Spectators.** Waiting trainees cheer while a fight is on. Idle creatures within 30 slabs walk over to the pit edge and cheer too, up to eight a fight.
- **Other shapes.** An Arena of any other shape, from an old map, keeps the original behaviour: its own pit, stairs and training posts.

Duels are not saved. After a load, a duel that was in progress stops, and the fighters pick training back up.

## Look

The whole floor is raked fighting sand. A dressed stone kerb with gold butterfly keys runs along the room's outer edge. Pit walls are dark masonry with a terracotta course. A red ring is painted round the pit floor, and a chalk sun with iron studs marks the centre.

The owner's walls carry audience gallery panels, which alternate between a portcullis arch with laurels and a laurel wreath. In a 5×5 Arena, oak bleachers back onto every straight wall except the middle of the north side, which has the bronze gong. Gilded victory cups stand in the walled corners.

## Art and rebuild

The [Blender scene](Arena.blend) holds the gallery walls, low course, bleachers, the old starting gate, gong, victory cup, trapdoor coaming and leaf, ladder, portcullis grille, its frame and the winch. The engine swings the leaves and turns the winch about their hinges (`queue_hinged_prop`). The [five material sets](pbr/) are sand, kerb, chalk sun, pit masonry and the colosseum atlas.

```sh
tools/arena/build.sh
cmake --build out/corridor/build --target keeperfx -j4
python3 tools/arena/stage.py
(cd tools/arena && python3 check.py)
./tools/play-arena.sh
```

`out/corridor/arena-qa/play.sh <tag>` runs the preview offscreen with a test hook. `TRAIN=1` sends everyone to train, and `PRISONER=<turn>` drops a hero archer into the pit at that turn. The hook logs the portcullis and every creature's state.

Each staging run keeps the previous preview in `out/corridor/arena-previous-*`. Each copy is about 2 GB, so delete old copies when you no longer need them.
