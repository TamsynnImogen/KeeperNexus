"""Export the Dungeon Keeper 2 Casino pieces and props for the Keeper Nexus Casino.

Run `blender -b --factory-startup --disable-autoexec -noaudio --python-exit-code 1
--python tools/export_dk2_casino.py -- "$HOME/Documents/Dungeon Keeper 2 Models" config/fxdata`.

Writes nexus-casino.dat (KNWCASN2) and nexus-casino.png, a strip of 512px material layers.
The source files are only read.

nexus-casino.dat: magic, u16 part count, then prop mesh parts (see room_mesh.c), then two
bytes per part: the piece it belongs to and its material layer within the strip.
"""

from io import BytesIO
from pathlib import Path
import struct
import sys

import bpy
from mathutils import Vector

# One DK2 tile is one Blender unit and one Keeper Nexus slab.
SLAB = 768
# Keep in step with WallTextureCasinoLast in engine_buckets.h. Each 512px layer holds
# four original textures in 256px cells, inset so filtering does not reach a neighbour.
MATERIAL_LAYERS = 6
CELL, INSET = 256, 8

PIECES = (  # Keep the order in step with enum CasinoPiece in engine_render.c.
    ("Room Models/Room Pieces/Casino/Floor Edge (Bar 00).blend", None),
    ("Room Models/Room Pieces/Casino/Floor Outside Corner (Bar 01).blend", None),
    ("Room Models/Room Pieces/Casino/Floor Inside Corner (Bar 02).blend", None),
    ("Room Models/Room Pieces/Casino/Interior Quarter (Bar 03).blend", None),
    ("Room Models/Room Pieces/Casino/Interior Floor (Bar 09).blend", None),
    ("Room Models/Room Pieces/Casino/Wall Segment A (Bar 07).blend", None),
    ("Room Models/Room Pieces/Casino/Wall Segment B (Bar 08).blend", None),
    ("Room Models/Room Pieces/Casino/Roulette Table.blend", None),
    ("Room Models/Room Pieces/Casino/Bar Table.blend", None),
    ("Room Models/Room Pieces/Casino/Barrel.blend", None),
    ("Room Models/Room Pieces/Casino/Alcove Barrels.blend", None),
    # The adjuster's pointer animation ends on one side; take each file's final pose.
    ("Environment Models/Props/Casino Pay Out Adjuster - indicatorleft.blend", "end"),
    ("Environment Models/Props/Casino Pay Out Adjuster.blend", "end"),
)


def image_of(material):
    for link in material.node_tree.links:
        if link.from_node.type == "TEX_IMAGE" and link.to_socket.name == "Base Color":
            return link.from_node.image
    raise ValueError(f"No base colour image in {material.name}")


def export_piece(path, pose, materials, textures):
    bpy.ops.wm.open_mainfile(filepath=str(path))
    scene = bpy.context.scene
    if pose == "end" and bpy.data.actions:
        scene.frame_set(int(max(a.frame_range[1] for a in bpy.data.actions)))
    obj = next(o for o in scene.objects if o.type == "MESH")
    evaluated = obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
    mesh = evaluated.to_mesh()
    mesh.calc_loop_triangles()
    uv = mesh.uv_layers.active.data
    lamp = Vector((-.32, -.42, .85)).normalized()
    parts = []
    for slot, material in enumerate(mesh.materials):
        image = image_of(material)
        if image.name not in materials:
            materials[image.name] = len(materials)
            textures.append(image.packed_file.data)
        indices, faces = {}, []
        for tri in mesh.loop_triangles:
            if tri.material_index != slot:
                continue
            corners = []
            for vertex, loop in zip(tri.vertices, tri.loops):
                p = obj.matrix_world @ mesh.vertices[vertex].co
                u, v = uv[loop].uv
                cell = materials[image.name]
                left = (cell % 4) % 2 * CELL + INSET
                top = (cell % 4) // 2 * CELL + INSET
                span = CELL - 2 * INSET
                u = (left + max(0, min(1, u)) * span) / 512
                v = (top + max(0, min(1, 1 - v)) * span) / 512
                key = (round(p.x * SLAB), round(-p.y * SLAB), round(p.z * SLAB), round(u * 65535), round(v * 65535))
                corners.append(indices.setdefault(key, len(indices)))
            normal = (obj.matrix_world.to_3x3() @ tri.normal).normalized()
            shade = round(255 * (.64 + .36 * max(0, normal.dot(lamp))))
            faces.append(struct.pack("<HHHB", *corners, shade))
        if not faces:
            continue
        data = struct.pack("<HHH", len(indices), len(faces), 0)
        data += b"".join(struct.pack("<hhhHH", *key) for key in indices)
        data += b"".join(faces)
        parts.append((data, materials[image.name] // 4))
    evaluated.to_mesh_clear()
    print(f"EXPORTED {path.stem}: {len(parts)} parts", flush=True)
    return parts


def main():
    from PIL import Image

    args = sys.argv[sys.argv.index("--") + 1:]
    models, out = Path(args[0]), Path(args[1])
    materials, textures, parts, owners = {}, [], [], []
    for piece, (relative, pose) in enumerate(PIECES):
        for data, layer in export_piece(models / relative, pose, materials, textures):
            parts.append(data)
            owners.append(struct.pack("<BB", piece, layer))
    if len(textures) > 4 * MATERIAL_LAYERS:
        raise ValueError(f"{len(textures)} materials exceed {MATERIAL_LAYERS} layers")
    payload = b"KNWCASN2" + struct.pack("<H", len(parts)) + b"".join(parts) + b"".join(owners)
    (out / "nexus-casino.dat").write_bytes(payload)
    strip = Image.new("RGBA", (512, 512 * MATERIAL_LAYERS))
    for index, data in enumerate(textures):
        with Image.open(BytesIO(data)) as source:
            span = CELL - 2 * INSET
            image = source.convert("RGBA").resize((span, span), Image.Resampling.LANCZOS)
        # Repeat the outer texels into the inset so the cell edge keeps its own colour.
        padded = Image.new("RGBA", (CELL, CELL))
        padded.paste(image.resize((CELL, CELL), Image.Resampling.NEAREST))
        padded.paste(image, (INSET, INSET))
        layer, cell = divmod(index, 4)
        strip.paste(padded, (cell % 2 * CELL, 512 * layer + cell // 2 * CELL))
    strip.save(out / "nexus-casino.png", optimize=True)
    print(f"CASINO {len(parts)} parts, {len(textures)} materials: {list(materials)}", flush=True)


main()
