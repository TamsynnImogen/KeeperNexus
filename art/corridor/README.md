# Keeper Nexus corridor preview

[Compare the in-game views](preview/index.html) or [inspect the Blender kit](studio.png). Last pass compares the first PBR preview on the left with the weathered version on the right. The other views compare the WFTO baseline with the new art. Select Corners to inspect the gold trim around the piers. Each pair uses the same camera position and Sandbox layout. Select Entrance to inspect the flags and the gold return at the Dungeon Heart. The [camera pan](preview/pan.mp4) shows 50 consecutive frames from the OpenGL preview, played at 15 fps.

Run these commands from the KeeperNexus checkout. The first opens the new corridor. The second opens the same level with the installed materials.

```sh
tools/play-corridor.sh
tools/play-corridor.sh --baseline
```

The game opens at the Dungeon Heart. Follow the north passage to the long gallery. Use the mouse wheel to inspect the lamps, wall ties and stone edges. Arrow keys move the camera. The test profiles have edge panning disabled. Pass standard game arguments to try other levels, for example `tools/play-corridor.sh -nointro -campaign keeporig -level 1`.

## What changes

The open preview and its baseline use independent copies of the local game data under `out/corridor`, with separate saves and settings. The baseline uses the same test map and lighting. The regular launcher and `out/stock-run` remain untouched. The material pack targets the OpenGL renderer. Shared reinforced wall, connector, claimed paving and torch slots can show up elsewhere within the preview. The [Dungeon Heart](../heart/README.md) also has an original kit and its own fortified preview. Other rooms and surrounding terrain still use existing art.

## Corridor layout

* Each visible claimed slab has a split enamel diamond in its centre. It uses the slab owner’s current colour even on rival territory. The shader uses the original slab coordinates before flipping channels at corners. [Two neighbouring owners](preview/ownership.png) · [Single owner](preview/paving.png)
* The split diamond on top of an owned wall uses the [owner’s team colour](preview/team-colours.png). The bronze setting, pier ornaments and floor rails retain their original finish. Unowned caps keep the base material.
* Each claimed slab checks the four adjacent slabs and four diagonals. The dark channel touches the wall. Its rail starts 0.52 subtiles out, leaving about 0.17 subtiles of clearance around a pier. A gold rail runs along its inner lip. It turns at inside corners and wraps around projecting corners. Open paving can have a decorative iron grate.
* One freestanding pennant marks the start of a continuous edge adjoining a revealed room, door, path or rock floor. The centre of the passage stays clear. Panels and piers contain no flags.
* The lantern uses an amber emission mask on the glass. Its bracket and cage share the wall depth pass. The preview skips the legacy torch sprite and flame. In isometric view the renderer projects the glass, wall and floor positions for up to 24 lamps per frame. Depth and facing attenuate the halo, with separate falloff for the light on the floor. This is a local lighting approximation. It does not cast dynamic shadows. Map lights still illuminate nearby stone and unrelated effects such as the Dungeon Heart remain active.

## Materials

Distorted mineral fractures, chipped bevels and oxide stains break up the stone. The material shader darkens recessed joints and the base of the wall. The editable [Blender kit](Corridor.blend) has six wall variants, a pier, a lantern, a pennant, a crown seal and five floor pieces. The assembled corner uses linked copies. The floors are baked from above to preserve the flat walking surface.

The [PBR maps](pbr/) contain seven 512 × 512 sets. Each has sRGB base colour, a tangent-space normal with positive green for up, and linear ambient occlusion, roughness and metallic in the red, green and blue channels. The shared metals atlas includes masonry, cloth and glass. The red channel of its emission map goes into the alpha of the packed ORM layer. The name `flags` refers to flagstone paving. The pennant is `wayfinder.dat`.

The OpenGL shader combines game lighting with a fixed soft key and approximate environment highlights for the isometric camera. It uses GGX for the metal response. Reflections do not sample the scene. The [PhotoCraft documents](textures/) control the conventional colour layers. Edit the Blender materials to change the PBR layers. Linear EXR intermediates preserve data channels independently of the Blender display transform.

## Rebuilding

The supplied preview is already built. To reproduce it with the existing local Linux build dependencies, Blender, PhotoCraft CLI, Pillow and the installed game data, run the following from the project root.

```sh
mkdir -p out/corridor/build
cp -a out/bevy/deps out/corridor/build/
cmake -S . -B out/corridor/build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DKFX_BEVY_RENDER=ON -DKFX_VERIFY_WORLD=OFF
cmake --build out/corridor/build --target keeperfx -j4
tools/corridor/export.sh
python3 tools/corridor/stage.py
python3 tools/corridor/check.py
```

Close both previews before staging. Staging preserves previous runtimes under a new directory. It packs the new mesh sections and selected KTX2 layers only into the test copy. The file `fxdata/corridor-v2.flag` enables the new layout and materials there. Keep it with `corridor-sign.dat` and `corridor-pbr.ktx2`. The check compares the packed maps to all 22 source images, checks the prop swatches, verifies the metal line is continuous and clears the pier, and confirms that the original room panels and baseline are intact.

The optional command `tools/corridor/bake.sh` regenerates the Blender file, PhotoCraft documents and PNGs from the procedural model. Back up manual artwork before running it. To use manual mesh edits, save the Blender file, run the export script and stage again. The exporter uses the mesh coordinates of the named pieces. Apply rotation and scale before export.
