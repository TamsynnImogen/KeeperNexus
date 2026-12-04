"""Export walking surfaces and fixtures for the four supplied Nexus room kits."""

import argparse
from io import BytesIO
from pathlib import Path
import sys
import tempfile

import bpy
from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
from export_wall_meshes import export_model_texture, model_part, save_mesh


ROOMS = (
    ("Arena", ("arena_floor_10a.001", "floor_9a.002", "offset.001"), "Arena Floor 1", "arena_floor_1"),
    ("Beast Den", ("bpen_floor_10.001", "bpen_floor_9a.002", "bpen_floor_7.001"), "Bpen Floor 1", "bpen_floor_1"),
    ("Spirit Chamber", ("spirit_chamber_floor_10.001", "spirit_chamber_floor_9a.002", "spirit_chamber_floor_7.001"),
        "Spirit Chamber Floor 1", "spirit_chamber_floor_1"),
    ("Tavern", ("tavern_floor_10a.001", "tavern_floor_9a.002", "tavern_floor_7.001"), "Tavern Floor 1", "tavern_floor_1"),
)
OVEN = ("base_geo", "gears", "head_geo", "shell", "support_structure", "turn_gears")
TILE_SCALE = 768 / 3.6


def open_scene(path):
    bpy.ops.wm.open_mainfile(filepath=str(path))
    return bpy.context.scene.objects


def get_part(obj, base_z, *, tile=False, height_scale=1):
    obj.data.calc_loop_triangles()
    ox, oy = obj.matrix_world.translation.xy

    def position(source, vertex):
        point = source.matrix_world @ vertex.co
        x, y = (point.x - ox) * TILE_SCALE, (oy - point.y) * TILE_SCALE
        if tile:
            x, y = max(-384, min(384, x)), max(-384, min(384, y))
        # Pin the lowest visible point to the walk plane. Preserve the
        # boundary shape above that plane without changing DK1 collision.
        z = max(0, (point.z - base_z) * TILE_SCALE * height_scale)
        return round(x), round(y), round(z)

    return model_part(obj, obj.data.loop_triangles, position, u_span=2)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("models", type=Path)
    parser.add_argument("fxdata", type=Path)
    args = parser.parse_args(sys.argv[sys.argv.index("--") + 1:])
    args.fxdata.mkdir(parents=True, exist_ok=True)
    root = args.models / "Room Models"
    assembly = root / "Assembled Rooms"
    payload = bytearray(b"KNWRMSF1")

    # The material order follows WallTextureLayer in engine_buckets.h.
    with tempfile.TemporaryDirectory() as scratch:
        scratch = Path(scratch)
        images = []

        def export_texture(obj, name):
            path = scratch / f"{name}.png"
            export_model_texture(obj.data.materials[0], path)
            images.append(path)

        for name, assembled, isolated_file, isolated_mesh in ROOMS:
            objects = open_scene(assembly / f"{name}.blend")
            arena = name == "Arena"
            for index, mesh in enumerate(assembled):
                obj = objects[mesh]
                payload.extend(get_part(obj, -3.8 if arena else 0, tile=True,
                    height_scale=0.30 if arena else 1))
                if index == 0 or (arena and index == 1):
                    export_texture(obj, f"{name}-{index}")
            objects = open_scene(root / "Room Pieces" / name / f"{isolated_file}.blend")
            payload.extend(get_part(objects[isolated_mesh], 0, tile=True))

        arena = open_scene(assembly / "Arena.blend")
        payload.extend(get_part(arena["fence_9a.002"], -3.8, tile=True, height_scale=0.30))
        den = open_scene(assembly / "Beast Den.blend")
        payload.extend(get_part(den["bpen_BeastGate"], 0))
        export_texture(den["bpen_BeastGate"], "gate")
        tavern = open_scene(assembly / "Tavern.blend")
        for mesh in OVEN:
            payload.extend(get_part(tavern[mesh], 0))
        export_texture(tavern[OVEN[0]], "oven")

        atlas = Image.new("RGB", (512, 512 * len(images)))
        for layer, path in enumerate(images):
            with Image.open(path) as image:
                atlas.paste(image.convert("RGB"), (0, layer * 512))
        png = BytesIO()
        atlas.save(png, "PNG")

    save_mesh(args.fxdata / "nexus-room-surfaces.dat", payload)
    save_mesh(args.fxdata / "nexus-room-surfaces.png", png.getvalue())


if __name__ == "__main__":
    main()
