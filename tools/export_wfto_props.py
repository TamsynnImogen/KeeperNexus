"""Export Keeper Nexus world props from the local WFTO Blender library."""

import argparse
from io import BytesIO
from math import radians
from pathlib import Path
import struct
import sys

import bpy
from mathutils import Matrix, Vector
from PIL import Image, ImageChops

sys.path.insert(0, str(Path(__file__).resolve().parent))
from export_wall_meshes import save_mesh


PROPS = "Environment Models/Props"
FURNITURE = "Environment Models/Furniture"
DEFENCES = "Environment Models/Defences"
PROJECTILES = "Remaining Models/Effects/Projectiles"

# Keep this order in sync with WftoProp in room_mesh.h. Widths are map units.
ASSETS = (
    ("gold-small", PROPS, "Goldpile Drop Small", 140),
    ("gold-medium", PROPS, "Goldpile Drop Medium", 213),
    ("gold-large", PROPS, "Goldpile Drop Large", 280),
    ("piglet", "Critters", "Micropiglet", 146, {"action": "idle"}),
    ("haste", PROPS, "Potion Haste", 91, {"objects": ("Haste",)}),
    ("hellfire", PROPS, "Potion Hellfire", 91, {"objects": ("HellFire",)}),
    ("freeze", PROPS, "Potion Quickfreeze", 91),
    ("book", "Remaining Models/Character Variants and Gear", "Book", 122),
    ("special", PROPS, "Artefact Unidentified", 173),
    ("hero-gate", PROPS, "Overworld Gateway", 510),
    ("prison-bars", "Room Models/Room Kits", "Prison", 259, {"objects": ("fence_11",), "rotation": 90}),
    ("crypt", PROPS, "Crypt A", 222),
    ("torture", FURNITURE, "Torturechamber A", 240),
    ("banner", FURNITURE, "Barracks Banner Short", 128),
    ("altar", FURNITURE, "Sanctuary Altar", 300),
    ("ballista", DEFENCES, "Ballista", 585, {"action": "fire"}),
    ("bolt", PROJECTILES, "Projectileballista", 232),
    ("arrow", PROJECTILES, "Projectilehuntress", 180),
    ("lightning", DEFENCES, "Storm Vortex", 325, {"reduction": .55}),
    ("sentry", DEFENCES, "Bombard", 430, {"action": "closed_fire"}),
    ("spirit", "Underworld Creatures", "Spirit", 162, {"action": "idle"}),
    ("wraith", "Underworld Creatures", "Wraith", 194, {"action": "idle"}),
)

SIZE = 512
PAD = 3
POSES = 17
LAMP = Vector((-.32, -.42, .85)).normalized()


def albedo(material, keep_alpha):
    nodes = material.node_tree.nodes
    with Image.open(BytesIO(nodes["_Diffuse"].image.packed_file.data)) as source:
        image = source.convert("RGBA" if keep_alpha else "RGB")
    emission = nodes.get("_Emissive")
    if emission and any(link.from_node == emission and link.to_socket.name == "Emission Color"
                        for link in material.node_tree.links):
        with Image.open(BytesIO(emission.image.packed_file.data)) as source:
            lit = ImageChops.add(image.convert("RGB"), source.convert("RGB").resize(image.size, Image.Resampling.LANCZOS))
        if keep_alpha:
            lit.putalpha(image.getchannel("A"))
        image = lit
    return image


def make_atlas(materials, output, keep_alpha):
    cell = SIZE if len(materials) == 1 else SIZE // 2
    if len(materials) > 4:
        raise ValueError(f"Too many materials in {output.name}")
    atlas = Image.new("RGBA" if keep_alpha else "RGB", (SIZE, SIZE))
    placements = {}
    inner = cell - 2 * PAD
    for i, material in enumerate(materials):
        texture = albedo(material, keep_alpha).resize((inner, inner), Image.Resampling.LANCZOS)
        x = (i % 2) * cell + PAD
        y = (i // 2) * cell + PAD
        atlas.paste(texture, (x, y))
        atlas.paste(texture.crop((0, 0, 1, inner)).resize((PAD, inner)), (x - PAD, y))
        atlas.paste(texture.crop((inner - 1, 0, inner, inner)).resize((PAD, inner)), (x + inner, y))
        for src, dst in ((y, y - PAD), (y + inner - 1, y + inner)):
            atlas.paste(atlas.crop((x - PAD, src, x + cell - PAD, src + 1)).resize((cell, PAD)), (x - PAD, dst))
        placements[material] = x, y, inner
    atlas.save(output)
    return placements


def sample_poses(objects, animation, vertices, map_point):
    tracks = []
    for obj in objects:
        candidate = bpy.data.actions.get(f"{animation} · {obj.name}")
        if candidate is None or obj.data.shape_keys is None:
            continue
        keys = obj.data.shape_keys
        curve = next(curve for curve in candidate.layers[0].strips[0].channelbags[0].fcurves
                     if curve.data_path == "eval_time")
        tracks.append((keys, curve, tuple(candidate.frame_range)))
    if not tracks:
        raise ValueError(f"No shape animation for {animation} in {bpy.data.filepath}")
    frames = []
    for frame in range(POSES):
        for keys, curve, (start, end) in tracks:
            keys.eval_time = curve.evaluate(start + (end - start) * frame / (POSES - 1))
        bpy.context.view_layer.update()
        deps = bpy.context.evaluated_depsgraph_get()
        evaluated = [obj.evaluated_get(deps) for obj in objects]
        frames.append(b"".join(struct.pack("<hhh", *map_point(evaluated[i], evaluated[i].data.vertices[v].co))
                               for i, v, _, _ in vertices))
    return frames


def export_asset(source, target, code, width, objects=None, rotation=0, action=None, reduction=1):
    bpy.ops.wm.open_mainfile(filepath=str(source))
    meshes = [obj for obj in bpy.context.scene.objects if obj.type == "MESH" and (objects is None or obj.name in objects)]
    if not meshes or (objects is not None and len(meshes) != len(objects)):
        raise ValueError(f"Missing mesh objects in {source.name}: {objects}")
    if reduction < 1:
        for i, obj in enumerate(meshes):
            modifier = obj.modifiers.new("Keeper Nexus mesh reduction", "DECIMATE")
            modifier.ratio = reduction
            deps = bpy.context.evaluated_depsgraph_get()
            evaluated = obj.evaluated_get(deps)
            mesh = bpy.data.meshes.new_from_object(evaluated, depsgraph=deps)
            reduced = bpy.data.objects.new(obj.name + " reduced", mesh)
            reduced.matrix_world = obj.matrix_world.copy()
            meshes[i] = reduced

    orientation = Matrix.Rotation(radians(rotation), 3, "Z")
    bounds = [orientation @ (obj.matrix_world @ v.co) for obj in meshes for v in obj.data.vertices]
    lo = Vector(tuple(min(point[i] for point in bounds) for i in range(3)))
    hi = Vector(tuple(max(point[i] for point in bounds) for i in range(3)))
    centre = (lo + hi) / 2
    centre.z = centre.z if code in ("arrow", "bolt") else lo.z
    scale = width / max(hi.x - lo.x, hi.y - lo.y)

    def map_point(obj, vertex):
        point = (orientation @ (obj.matrix_world @ vertex) - centre) * scale
        return round(point.x), round(-point.y), round(point.z)

    materials = dict.fromkeys(material for obj in meshes for material in obj.data.materials)
    tiles = make_atlas(materials, target / "models" / f"wfto-{code}.png", code.startswith("gold-"))
    vertices = {}
    faces = []
    for i, obj in enumerate(meshes):
        mesh = obj.data
        mesh.calc_loop_triangles()
        uvs = mesh.uv_layers.active.data
        normals = (orientation @ obj.matrix_world.to_3x3()).inverted().transposed()
        for tri in mesh.loop_triangles:
            x, y, inner = tiles[mesh.materials[tri.material_index]]
            corners = []
            for v, loop in zip(tri.vertices, tri.loops):
                u, t = uvs[loop].uv
                tex = [round((offset + .5 + (inner - 1) * min(max(f, 0), 1)) * 65535 / SIZE)
                       for offset, f in ((x, u), (y, 1 - t))]
                corners.append(vertices.setdefault((i, v, *tex), len(vertices)))
            shade = round(255 * (.66 + .34 * max(0, (normals @ tri.normal).normalized().dot(LAMP))))
            faces.append(struct.pack("<HHHB", *corners, shade))
    if not 0 < len(vertices) <= 4096 or not 0 < len(faces) <= 4096:
        raise ValueError(f"{code} exceeds prop limits: {len(vertices)} vertices, {len(faces)} triangles")
    rest = b"".join(struct.pack("<hhhHH", *map_point(meshes[i], meshes[i].data.vertices[v].co), u, t)
                    for i, v, u, t in vertices)
    poses = sample_poses(meshes, action, vertices, map_point) if action else []
    print(f"Exported {code}: {len(vertices)} vertices, {len(faces)} triangles, {len(poses)} poses", flush=True)
    return struct.pack("<HHH", len(vertices), len(faces), len(poses)) + rest + b"".join(faces + poses)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library", type=Path)
    parser.add_argument("fxdata", type=Path)
    args = parser.parse_args(sys.argv[sys.argv.index("--") + 1:])
    fxdata = args.fxdata.resolve()
    (fxdata / "models").mkdir(parents=True, exist_ok=True)
    library = args.library.resolve()
    payload = bytearray(b"KNWPROP1")
    for code, folder, name, width, *options in ASSETS:
        payload.extend(export_asset(library / folder / f"{name}.blend", fxdata, code, width,
                                    **(options[0] if options else {})))
    save_mesh(fxdata / "wfto-props.dat", payload)


if __name__ == "__main__":
    main()
