# Portal

[Watch a takeover](preview/claim.mp4) · [Unclaimed](preview/neutral.png) · [Red keeper](preview/claimed.png) · [Blue keeper](preview/claimed-blue.png) · [Blender scene](Portal.blend)

From the Keeper Nexus project root, launch the isolated demonstration with `./tools/play-portal.sh`. The camera moves from the Heart to the portal after the intro. This sandbox map reveals the gate and uses `CHANGE_SLAB_OWNER` on turn 260, about 13 seconds at normal speed. The takeover timer belongs to the demonstration map alone.

The neutral portal cycles through red, blue, green, yellow, white, purple, black and orange. The lights blend during the last part of each second. Ownership selects the keeper’s assigned colour on every render. The smoke, spiral floor, crystals, offering dishes and arched wall details use that same colour. Fortified walls keep their owner's heraldry. The blue preview tests a blue palette assigned to player zero.

## Construction

The [room concept](../room-references/01-portal.png) informed the crescent gate, stepped threshold, brass orbits and corner fittings. The square threshold has a dark slate spiral, four luminous arcs and brass corner fittings. A pair of bronze bowls hold individually cut stones, with taller crystal stands on the opposite diagonal. The Portal has a [dedicated PBR atlas](pbr/) with veined volcanic stone, polished brass and oxidised bronze. Its three maps ship together in `portal-pbr.ktx2`. Atlas slots 10, 12, 14 and 15 select the gem facets, spiral relief, inlays and shard highlights.

The [Blender studio view](studio.png) shows the hardware in turquoise. Its spiral inlay stands in for the game shader. The rings have an open centre in Blender. In the game, 64 translucent particles per portal form two rising smoke trails and a dense inner plume. Their motion follows the game clock and uses no simulation objects or random numbers. The renderer sorts them by depth and blends them against the stone and moving brass rings. See the [in-game clip](preview/claim.mp4) for the effect.

The preview loads `nexus-portal.dat` alongside the installed gateway. It retains the entrance room, creature generation and navigation rules. The original gateway remains available to the regular game. The demonstration is separate from the Heart and corridor maps.

## Rebuild

Use the [corridor preview build](../corridor/README.md) and the existing Heart kit. With the portal preview closed, run these commands from the checkout. The first rebuilds the editable scene from the generator. Staging retains previous preview installations in backup folders.

```sh
tools/portal/build.sh
cmake --build out/corridor/build --target keeperfx -j4
python3 tools/portal/stage.py
python3 tools/portal/check.py
```

To export a manually edited scene instead of regenerating it, replace the first command with `blender -b --disable-autoexec art/portal/Portal.blend --python-exit-code 1 -P tools/portal/export.py`. Preserve the five component names, local coordinates and shape key order. The NumPy check samples 16 intervals between each pair of poses at both supported room sizes.
