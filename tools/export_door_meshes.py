"""Export the supplied WFTO doors into a Keeper Nexus runtime's fxdata directory.

blender -b --factory-startup --disable-autoexec --python-exit-code 1 \
  --python tools/export_door_meshes.py -- PATH_TO_WFTO_DOORS RUNTIME/fxdata
"""

import argparse
from io import BytesIO
from pathlib import Path
import struct
import sys

import bpy
from mathutils import Vector
from PIL import Image, ImageChops

sys.path.insert(0, str(Path(__file__).resolve().parent))
from export_wall_meshes import save_mesh

DOORS = {
    "wood": "Wooden Door.blend",
    "braced": "Possessiondoor.blend",
    "steel": "Green Theme Portcullis.blend",
    "magic": "Glacial Door.blend",
    "secret": "Door Dark Empire.blend",
    "midas": "Midas Door.blend",
}
PARTS = 12
POSES = 13
ATLAS_SIZE = 512
CELL = 256
PAD = 2
LAMP = Vector((-.32, -.42, .85)).normalized()


def mesh_triangles(obj, code):
    mesh = obj.data
    mesh.calc_loop_triangles()
    if code != "steel":
        return list(mesh.loop_triangles)
    # The source has a pair of perpendicular doors superimposed at the origin.
    # Keep its X-aligned arch and gate. The game rotates the result for Y doors.
    return [tri for tri in mesh.loop_triangles
            if all(abs((obj.matrix_world @ mesh.vertices[i].co).y) < .41 for i in tri.vertices)]


def make_atlas(materials, output):
    if len(materials) > 4:
        raise ValueError(f"{output.name} has more than four door materials")
    atlas = Image.new("RGB", (ATLAS_SIZE, ATLAS_SIZE))
    cells = {}
    for i, material in enumerate(materials):
        nodes = material.node_tree.nodes
        diffuse = nodes["_Diffuse"].image.packed_file.data
        tex = Image.open(BytesIO(diffuse)).convert("RGB")
        glow = nodes.get("_Emissive")
        if glow is not None and any(link.from_node == glow and link.to_socket.name == "Emission Color"
                                    for link in material.node_tree.links):
            glow_image = Image.open(BytesIO(glow.image.packed_file.data)).convert("RGB")
            tex = ImageChops.add(tex, glow_image.resize(tex.size, Image.Resampling.LANCZOS))
        inner = CELL - 2 * PAD
        tile = tex.resize((inner, inner), Image.Resampling.LANCZOS)
        # Extend edge texels to avoid sampling a neighbouring material at cell boundaries.
        x, y = (i % 2) * CELL, (i // 2) * CELL
        atlas.paste(tile, (x + PAD, y + PAD))
        for edge in (0, inner - 1):
            side = tile.crop((edge, 0, edge + 1, inner)).resize((PAD, inner))
            atlas.paste(side, (x + (0 if edge == 0 else CELL - PAD), y + PAD))
        for edge in (0, inner - 1):
            src = y + PAD + edge
            row = atlas.crop((x, src, x + CELL, src + 1)).resize((CELL, PAD))
            atlas.paste(row, (x, y + (0 if edge == 0 else CELL - PAD)))
        cells[material] = x, y
    atlas.save(output)
    return cells


def pack_part(obj, triangles, cells, scale, code):
    mesh = obj.data
    uv_layer = mesh.uv_layers.active.data
    indices, faces = {}, []
    normal_matrix = obj.matrix_world.to_3x3()
    for tri in triangles:
        x, y = cells[mesh.materials[tri.material_index]]
        corners = []
        for vertex, loop in zip(tri.vertices, tri.loops):
            u, v = uv_layer[loop].uv
            uv = []
            for offset, component in ((x, u), (y, 1 - v)):
                pixel = offset + PAD + .5 + (CELL - 2 * PAD - 1) * min(max(component, 0), 1)
                uv.append(round(pixel * 65535 / ATLAS_SIZE))
            corners.append(indices.setdefault((vertex, *uv), len(indices)))
        light = max(0, (normal_matrix @ tri.normal).normalized().dot(LAMP))
        faces.append(struct.pack("<HHHB", *corners, round(255 * (.67 + .33 * light))))
    if not indices or len(indices) > 4096 or len(faces) > 4096:
        raise ValueError(f"Unsupported door geometry size: {obj.name}, {len(indices)} vertices, {len(faces)} triangles")

    def position(co, lift=0):
        p = obj.matrix_world @ co
        return round(p.x * scale), round(-p.y * scale), round((p.z + lift) * 210)

    poses = []
    keys = mesh.shape_keys
    if keys is not None:
        action = next(a for a in bpy.data.actions if a.name.casefold() == f"open · {obj.name}".casefold())
        curve = action.layers[0].strips[0].channelbags[0].fcurves[0]
        start, end = action.frame_range
        for i in range(POSES):
            keys.eval_time = curve.evaluate(start + (end - start) * i / (POSES - 1))
            bpy.context.view_layer.update()
            data = obj.evaluated_get(bpy.context.evaluated_depsgraph_get()).data
            poses.append(b"".join(struct.pack("<hhh", *position(data.vertices[v].co)) for v, _, _ in indices))
    elif code == "midas" and obj.name == "door":
        # The supplied Midas file has a static leaf. Sink it into the floor as the door opens.
        depth = max((obj.matrix_world @ v.co).z for v in mesh.vertices) + .05
        for i in range(POSES):
            lift = -depth * i / (POSES - 1)
            poses.append(b"".join(struct.pack("<hhh", *position(mesh.vertices[v].co, lift)) for v, _, _ in indices))

    payload = struct.pack("<HHH", len(indices), len(faces), len(poses))
    payload += b"".join(struct.pack("<hhhHH", *position(mesh.vertices[v].co), u, w) for v, u, w in indices)
    payload += b"".join(faces) + b"".join(poses)
    return payload


def export_door(path, fxdata, code):
    bpy.ops.wm.open_mainfile(filepath=str(path))
    # The common beam is an alternative intact leaf occupying the same space as the two animated leaves.
    objects = [o for o in bpy.context.scene.objects if o.type == "MESH" and o.name != "wooden_door_beam"]
    parts = [(obj, mesh_triangles(obj, code)) for obj in objects]
    if not 0 < len(parts) <= PARTS:
        raise ValueError(f"{path.name} has an unsupported number of door parts")
    extent = max(abs((obj.matrix_world @ obj.data.vertices[v].co).x)
                 for obj, triangles in parts for tri in triangles for v in tri.vertices)
    materials = dict.fromkeys(obj.data.materials[tri.material_index] for obj, triangles in parts for tri in triangles)
    cells = make_atlas(materials, fxdata / "models" / f"door-{code}.png")
    output = b"KNWDOOR1" + b"".join(pack_part(obj, triangles, cells, 386 / extent, code)
                                   for obj, triangles in parts)
    output += bytes(6 * (PARTS - len(parts)))
    save_mesh(fxdata / f"door-{code}.dat", output)
    print(f"Exported {code} from {path.name}: {len(parts)} parts, {len(cells)} materials, {len(output)} bytes", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("fxdata", type=Path)
    args = parser.parse_args(sys.argv[sys.argv.index("--") + 1:])
    (args.fxdata / "models").mkdir(parents=True, exist_ok=True)
    for code, name in DOORS.items():
        export_door(args.source / name, args.fxdata, code)


if __name__ == "__main__":
    main()
