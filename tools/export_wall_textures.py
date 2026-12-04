"""Stage full-color terrain albedo from a local War for the Overworld texture export."""

import argparse
from pathlib import Path
import tempfile

from PIL import Image


TEXTURE_SIZE = 512
# Array layers in the order defined by WallTextureLayer in engine_buckets.h.
# Each entry gives the retained source saturation and the RGB channel gains.
ALBEDO = (
    ("terrain_dirt_walls_d.png", 0.75, (1.18, 1.10, 0.94)),
    ("terrain_impenetrable_walls_d.png", 0.55, (1.32, 1.12, 0.83)),
    ("terrain_stone_walls_d.png", 0.40, (1.35, 1.17, 1.02)),
    ("terrain_dirt_top_d.png", 0.35, (1.34, 1.06, 0.70)),
    ("terrain_impenetrable_top_d.png", 0.55, (1.22, 1.02, 0.76)),
    ("terrain_stone_top_d.png", 0.40, (1.20, 1.06, 0.92)),
)
STANDARD = ("standard-wall.png", "standard-topper.png") + tuple(
    f"standard-wall-{variant}.png" for variant in "bcdef"
) + ("standard-connector-side.png", "standard-connector-top.png", "standard-floor-a.png", "standard-floor-b.png", "wall-torch.png",
     "heart-floor.png", "heart-steps.png", "heart-core.png", "gateway-floor.png", "gateway-stones.png", "gold-deposit.png")
TREASURY = tuple(f"treasury-wall-{variant}.png" for variant in "abc") + tuple(
    f"treasury-floor-{variant}.png" for variant in ("interior", "edge", "corner", "single")
) + ("treasury-trim.png", "treasury-gold.png", "treasury-gold-large.png")
LAIR_AND_PEN = tuple(
    name
    for room, props in (("lair", ("wood", "light", "bed")), ("pen", ("wood", "props")))
    for name in (
        *(f"{room}-wall-{variant}.png" for variant in "abcd"),
        *(f"{room}-floor-{variant}.png" for variant in ("interior", "edge", "corner", "single")),
        *(f"{room}-{prop}.png" for prop in props),
    )
) + ("pen-props-coverage.png",)
WALL_PANELS = tuple(f"panel-{name}.png" for name in ("standard", "treasury", "lair", "pen", "connector"))
WORK_ROOM_THEMES = ("barracks", "archives", "foundry")
WORK_ROOMS = (
    *(f"panel-{theme}.png" for theme in WORK_ROOM_THEMES),
    *(f"{theme}-floor-{pattern}.png" for theme in WORK_ROOM_THEMES for pattern in ("interior", "edge", "corner", "single")),
    "barracks-dummy.png", "barracks-rack.png", "archives-shelf.png", "foundry-anvil.png",
    "foundry-furnace.png", "foundry-fire.png",
)
RESOURCE_SURFACES = ("obsidian-wall.png", "obsidian-top.png", "obsidian-cap.png", "lava.png")
EXTRA_ROOM_THEMES = ("prison", "torture", "crypt", "sanctuary", "garrison", "alchemy")
EXTRA_ROOMS = (
    *(f"panel-{theme}.png" for theme in EXTRA_ROOM_THEMES),
    *(f"{theme}-floor-{pattern}.png" for theme in EXTRA_ROOM_THEMES + ("bridge-wood", "bridge-stone")
      for pattern in ("interior", "edge", "corner", "single")),
    "prison-props.png", "torture-connector.png", "sanctuary-props.png", "garrison-decor.png", "crypt-bones.png",
    "alchemy-clutter.png", "alchemy-cauldron.png", "blood.png", "toxic.png",
    "permafrost-side.png", "permafrost-top.png", "brimstone-side.png", "brimstone-top.png",
)


def grade_albedo(texture, saturation, gains):
    # Blend each channel toward luminance before warming it. The matrix keeps
    # the detail in the RGB source, and zero input stays black.
    luma = (0.2126, 0.7152, 0.0722)
    matrix = []
    for channel, gain in enumerate(gains):
        row = [weight * (1.0 - saturation) for weight in luma]
        row[channel] += saturation
        matrix.extend([coefficient * gain for coefficient in row] + [0.0])
    return texture.convert("RGB", tuple(matrix))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("texture_directory", type=Path)
    parser.add_argument("game_directory", type=Path)
    parser.add_argument("--theme-textures", type=Path, help="Include Standard surfaces projected by export_wall_meshes.py")
    parser.add_argument("--dirt-floor", type=Path, help="Include the two earth_floor_d.png variants and the exported water textures")
    parser.add_argument("--treasury", action="store_true", help="Include the projected Treasury materials")
    parser.add_argument("--lair-and-pen", action="store_true", help="Include the Lair and Slaughterpen materials")
    parser.add_argument("--ceilings", action="store_true", help="Include the rock albedo used by the Natural Ceiling profiles")
    parser.add_argument("--wall-panels", type=Path, help="Include the textures using the authored wall panel UVs")
    parser.add_argument("--work-rooms", type=Path, help="Include the Barracks, Archives and Foundry textures")
    parser.add_argument("--resource-surfaces", type=Path, help="Include the WFTO Obsidian, gold and lava textures")
    parser.add_argument("--extra-rooms", type=Path,
        help="Include the Prison, Torture Chamber, Crypt, Sanctuary, Garrison and bridge textures")
    args = parser.parse_args()
    output = args.game_directory / "fxdata" / "wall-albedo.png"
    if not output.parent.is_dir():
        parser.error(f"Game data directory does not exist: {output.parent}")
    if args.dirt_floor and not args.theme_textures:
        parser.error("--dirt-floor also requires --theme-textures for the water textures")
    if args.treasury and not args.dirt_floor:
        parser.error("--treasury requires the dirt and water layers from --dirt-floor")
    if args.lair_and_pen and not args.treasury:
        parser.error("--lair-and-pen requires the preceding Treasury layers from --treasury")
    if args.ceilings and not args.lair_and_pen:
        parser.error("--ceilings requires the preceding Lair and Slaughterpen layers")
    if args.wall_panels and not args.ceilings:
        parser.error("--wall-panels requires the preceding ceiling layer")
    if args.work_rooms and not args.wall_panels:
        parser.error("--work-rooms requires the preceding authored wall layers")
    if args.resource_surfaces and not args.work_rooms:
        parser.error("--resource-surfaces requires the preceding room layers")
    if args.extra_rooms and not args.resource_surfaces:
        parser.error("--extra-rooms requires the preceding resource surface layers")

    layer_count = len(ALBEDO) + len(STANDARD) * bool(args.theme_textures)
    if args.dirt_floor:
        layer_count += 4
    if args.treasury:
        layer_count += len(TREASURY)
    if args.lair_and_pen:
        layer_count += len(LAIR_AND_PEN)
    if args.ceilings:
        layer_count += 1
    if args.wall_panels:
        layer_count += len(WALL_PANELS)
    if args.work_rooms:
        layer_count += len(WORK_ROOMS)
    if args.resource_surfaces:
        layer_count += len(RESOURCE_SURFACES)
    if args.extra_rooms:
        layer_count += len(EXTRA_ROOMS)
    atlas = Image.new("RGBA" if args.theme_textures else "RGB", (TEXTURE_SIZE, TEXTURE_SIZE * layer_count))
    for layer, (name, saturation, gains) in enumerate(ALBEDO):
        with Image.open(args.texture_directory / name) as source:
            texture = source.convert("RGB").resize((TEXTURE_SIZE, TEXTURE_SIZE), Image.Resampling.LANCZOS)
            atlas.paste(grade_albedo(texture, saturation, gains), (0, TEXTURE_SIZE * layer))
    if args.theme_textures:
        wall_a = None
        for layer, name in enumerate(STANDARD, start=len(ALBEDO)):
            texture_directory = args.resource_surfaces if name == "gold-deposit.png" and args.resource_surfaces else args.theme_textures
            with Image.open(texture_directory / name) as source:
                texture = source.convert("RGBA").resize((TEXTURE_SIZE, TEXTURE_SIZE), Image.Resampling.LANCZOS)
                if name == "standard-wall.png":
                    wall_a = texture
                elif name.startswith("standard-wall-"):
                    # Let base masonry show through where a variant's model
                    # is narrower than the shared facing.
                    texture = Image.alpha_composite(wall_a, texture)
                atlas.paste(texture, (0, layer * TEXTURE_SIZE))

    if args.dirt_floor:
        layer = len(ALBEDO) + len(STANDARD)
        with Image.open(args.dirt_floor) as source:
            if source.width != 2 * source.height:
                parser.error("The dirt floor texture must contain two square variants side by side")
            half = source.height
            # The right half belongs to earth_floor_1. The other is earth_floor_2.
            for x in (half, 0):
                tile = source.crop((x, 0, x + half, half)).convert("RGB")
                tile = tile.resize((TEXTURE_SIZE, TEXTURE_SIZE), Image.Resampling.LANCZOS)
                atlas.paste(tile, (0, layer * TEXTURE_SIZE))
                layer += 1
        for name in ("water-surface.png", "water-foam.png"):
            with Image.open(args.theme_textures / name) as source:
                texture = source.convert("RGBA").resize((TEXTURE_SIZE, TEXTURE_SIZE), Image.Resampling.LANCZOS)
                atlas.paste(texture, (0, layer * TEXTURE_SIZE))
            layer += 1

    if args.treasury:
        for name in TREASURY + (LAIR_AND_PEN if args.lair_and_pen else ()):
            texture_directory = args.resource_surfaces if name in ("treasury-gold.png", "treasury-gold-large.png") and args.resource_surfaces else args.theme_textures
            with Image.open(texture_directory / name) as source:
                texture = source.convert("RGBA")
                atlas.paste(texture, (0, layer * TEXTURE_SIZE))
            layer += 1

    if args.ceilings:
        with Image.open(args.texture_directory / "terrain_impenetrable_top_d.png") as source:
            rock = source.convert("RGB").resize((TEXTURE_SIZE, TEXTURE_SIZE), Image.Resampling.LANCZOS)
            atlas.paste(grade_albedo(rock, 0.60, (1.15, 1.02, 0.81)), (0, layer * TEXTURE_SIZE))
        layer += 1

    for directory, textures in ((args.wall_panels, WALL_PANELS), (args.work_rooms, WORK_ROOMS),
                                (args.resource_surfaces, RESOURCE_SURFACES), (args.extra_rooms, EXTRA_ROOMS)):
        if directory is None:
            continue
        for name in textures:
            with Image.open(directory / name) as source:
                texture = source.convert("RGBA").resize((TEXTURE_SIZE, TEXTURE_SIZE), Image.Resampling.LANCZOS)
                atlas.paste(texture, (0, layer * TEXTURE_SIZE))
            layer += 1

    with tempfile.NamedTemporaryFile(dir=output.parent, delete=False) as stream:
        staged = Path(stream.name)
        atlas.save(stream, format="PNG")
    staged.replace(output)
    print(f"Wrote {output} with {layer_count} full-color textures")


if __name__ == "__main__":
    main()
