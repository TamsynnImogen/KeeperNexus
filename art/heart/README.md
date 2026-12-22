# Dungeon Heart

[Compare the open room](preview/index.html) · [See the fortified room](preview/vault.png) · [Watch the heartbeat](preview/heartbeat.mp4) · [Inspect the Blender kit](studio.png)

Run from the Keeper Nexus checkout.

| Command | Preview |
| --- | --- |
| `tools/play-heart.sh` | Fortified Heart, with the north and west walls in place and two open approaches |
| `tools/play-corridor.sh` | Heart inside the open corridor ring |
| `tools/play-corridor.sh --baseline` | Same open layout using the installed assets |

These launches use separate profiles and data under `out/corridor`. The fortified layout moves three starting imps off the new walls. None of the launchers writes art into the regular installation.

## Construction

[The kit](Dungeon%20Heart.blend) uses the project's [concept](../room-references/07-dungeon-heart.png) and stone and metal materials from the original corridor. The smooth ruby is suspended over a three-tier plinth between four stone talons. Raised gold branches follow the ruby surface. Half and quarter diamonds finish the pavement at room boundaries. A gold-lined blood channel follows the perimeter with rounded elbows and four inlets. Each inlet feeds a glowing ring around the keeper’s diamond. The crystals cast a soft red glow on the surrounding masonry. The wall relief appears on adjoining fortified faces owned by the Heart's keeper.

The game reads thirteen poses, including a matching start and end, from the Blender shape keys. The existing Soul Container animation drives contraction and release. A 49 by 49 surface grid includes the steps, talons and bowls. Collision stops at the coal bed and excludes the fire and floating core. The preview directs the Heart’s existing smoke to the four cinder bowls in turn. The smoke uses the keeper’s colour, with shorter plumes for the single-slab room. [See the blue team test](preview/smoke-blue.png). Each brazier has seven moving tongues of fire with separate timing and flickering warm light in isometric view. The geometry and the shader follow the same interpolated game clock. The room uses the game's existing centred 3 by 3 and single-slab Heart placement rules. The captures show a 3 by 3 room.

The core’s ruby material uses slot 13. Its two UV coordinates carry smooth diffuse and highlight values within that swatch. Regenerate these coordinates through the model script when reshaping the shell. The preview check samples eight steps per pose interval at both room sizes to catch collapsed and inverted faces after coordinate rounding.

Floor swatches encode local XY coordinates for the seal glow. The wall uses the left half of each swatch on the steps layer to store local X and height. Steps and metal bowls use the right half. Slot 15 on this layer is reserved for fire. Its seven horizontal subdivisions identify the tongues and V controls the colour ramp from base to tip.

The [PBR maps](pbr/) are 512 by 512. The renderer reads base colour, tangent-space normals and linear ambient occlusion, roughness and metallic, with emission stored in the alpha of the last layer. The [PhotoCraft document](textures/heart.pcraft) supplies the conventional colour atlas. The Blender source keeps all five mesh components editable.

## Rebuild

Use the preview build in [the corridor instructions](../corridor/README.md). With the previews closed, run the following in the project root. The first command rebuilds the procedural source and replaces any manual edits to the kit. Staging backs up previous preview runtimes.

```sh
tools/heart/build.sh
cmake --build out/corridor/build --target keeperfx -j4
python3 tools/corridor/stage.py
python3 tools/corridor/check.py
```

To export mesh edits without regenerating the Blender scene, use `blender -b --disable-autoexec 'art/heart/Dungeon Heart.blend' --python-exit-code 1 -P tools/heart/export.py` before staging. Keep the component names, local coordinates and pose order intact.
