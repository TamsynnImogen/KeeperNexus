# Guard Post

An original watch station made from the
[reference sheet](../room-references/16-guard-post.png). It replaces the WFTO
Garrison floor and the stock guard flags on guard posts.

- **Floor**: slate pavers. Every outer edge gets a band of coping with merlons
  and machicolation slots. Each pennant stands on a chamfered octagonal plinth
  with a steel watchful-eye badge.
- **Watch platform** on the room's centre slab: a stone base with two steps
  facing south, a plank deck, a one-sided timber breastwork with brass
  diamonds, and a pennant.
- **Pennants** on alternate slabs: teal swallowtails with a white eye and an
  owner-coloured hem. They replace the stock guard flag objects, which are no
  longer drawn on guard posts.
- **Beacon baskets** at the outer corners: an iron basket of embers that casts
  a flickering light.
- **Alarm bells** (north and south edges) and **crossbow racks** (west and
  east edges) at the middle of an outer edge, on every third slab.

- **Watch walls** in front of the owner's fortified walls: stone courses, quoined
  pilasters, stepped battlements, a flared arrow slit with an iron-strapped
  shutter round a lit crack, and two eye pennants. Short walls get a low
  crenellated course. These replace the WFTO Garrison wall texture, which
  guard posts used before. The row along a wall is reserved, as in the Barracks.
  The wall face behind a panel is drawn flat, without the stock relief,
  connector pillars or wall torches, which would otherwise poke through. The
  torches' light still shines.
  In an inside corner, the north or south panel runs into the corner, and the
  east or west panel is shortened to stop against its front face.

Each piece takes one subtile. That subtile is blocked for pathing, so
creatures walk round it. The plinth the stock game raises under guard posts is
flattened to normal floor height, as for the Barracks and Temple.

## Build

```sh
tools/guardpost/build.sh                     # numpy maps → PhotoCraft finish → Blender → nexus-guardpost.dat
python3 tools/guardpost/stage.py             # isolated preview in out/corridor/guardpost
(cd tools/guardpost && python3 check.py)
tools/play-guardpost.sh
```

The preview has a 5×5 post beside the heart. A yard to its east has a lone
post, a 3×1 row and a 3×3 post in an inside corner of walls with wall torches.

The kit shares the Garrison layers with the Barracks. Bit 64 of the team
byte selects the Guard Post sets, which take array layers
`u_casino_layers.y+177` to `+188` after the bridge sets. They load only when
the Barracks and bridge sets are loaded.

The kit has also been installed into every room preview. Each staging run leaves
an `out/corridor/guardpost-previous-*` copy of about 2 GB. Delete it once the
new preview works.
