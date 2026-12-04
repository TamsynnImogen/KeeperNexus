"""Export the supplied Wooden Bridge and Stone Bridge room kits for Keeper Nexus."""

import argparse
from io import BytesIO
from pathlib import Path
import sys

import bpy
from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
from export_wall_meshes import model_part, save_mesh
from export_wfto_props import albedo


# Part order matches shape_edges in queue_bridge_slab. Each reference height
# puts the main walking surface at the engine's bridge floor height.
WOOD = ("w_bridge", (
    ("10e", .415), ("9b", .407), ("7a", 2.020),
    ("8b", .407), ("2", 2.020), ("1", 2.037),
))
STONE = ("stone_bridge", (
    ("10d", 0), ("9b", .943), ("7", .943),
    ("8b", .943), ("2", .943), ("1", .943),
))
SCALE = 768 / 3.6  # One kit tile spans three 256-unit subtiles.
TEXTURE_SIZE = 512


def export_kit(path, kit):
    prefix, pieces = kit
    bpy.ops.wm.open_mainfile(filepath=str(path))
    parts = bytearray()
    for suffix, height in pieces:
        obj = bpy.context.scene.objects[f"{prefix}_{suffix}"]
        # The kit objects have individual pivots that put their open edges
        # one half-tile from the centre even when the display grid is offset.
        x, y = obj.matrix_world.translation.xy

        def position(mesh_object, vertex):
            point = mesh_object.matrix_world @ vertex.co
            return round((point.x - x) * SCALE), round((y - point.y) * SCALE), round((point.z - height) * SCALE)

        obj.data.calc_loop_triangles()
        parts.extend(model_part(obj, obj.data.loop_triangles, position))
    material = obj.data.materials[0]
    return parts, albedo(material, keep_alpha=False).resize((TEXTURE_SIZE, TEXTURE_SIZE), Image.Resampling.LANCZOS)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("wooden_bridge", type=Path)
    parser.add_argument("stone_bridge", type=Path)
    parser.add_argument("fxdata", type=Path)
    args = parser.parse_args(sys.argv[sys.argv.index("--") + 1:])
    args.fxdata.mkdir(parents=True, exist_ok=True)

    payload = bytearray(b"KNWBRDG1")
    atlas = Image.new("RGB", (TEXTURE_SIZE, 2 * TEXTURE_SIZE))
    for i, (path, kit) in enumerate(((args.wooden_bridge, WOOD), (args.stone_bridge, STONE))):
        parts, texture = export_kit(path.resolve(), kit)
        payload.extend(parts)
        atlas.paste(texture, (0, i * TEXTURE_SIZE))

    image_bytes = BytesIO()
    atlas.save(image_bytes, format="PNG")
    save_mesh(args.fxdata / "bridge-kits.dat", payload)
    save_mesh(args.fxdata / "bridge-materials.png", image_bytes.getvalue())


if __name__ == "__main__":
    main()
