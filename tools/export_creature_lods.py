"""Blender-side KNCRMD03 geometry, shared albedo atlas and cloth authoring."""
import math
import struct

import bpy
import numpy as np
from mathutils import Matrix
from mathutils.kdtree import KDTree


def albedo(material):
    if material and material.node_tree:
        nodes = material.node_tree.nodes
        for node in nodes:
            if node.type == "BSDF_PRINCIPLED":
                for link in node.inputs["Base Color"].links:
                    if link.from_node.type == "TEX_IMAGE" and link.from_node.image:
                        return link.from_node.image
        for node in nodes:
            if node.type == "TEX_IMAGE" and node.image and not node.image.colorspace_settings.is_data:
                return node.image
    raise ValueError(f"Missing base colour image on {material}")


def atlas(parts, size):
    # The renderer binds one layer per creature. Reuse the same tile across
    # material slots (e.g. body and feet) and extrude a two-pixel gutter.
    tiles = {}
    mapping = {}
    for part in parts:
        for slot in sorted({p.material_index for p in part.data.polygons}):
            image = albedo(part.material_slots[slot].material)
            mapping[part, slot] = tiles.setdefault(image, len(tiles))
    side = math.ceil(math.sqrt(len(tiles)))
    tile = size // side
    if tile < 16:
        raise ValueError("Too many material images")
    rgba = np.zeros((size, size, 4), dtype=np.float32)
    for image, index in tiles.items():
        if not image.has_data:
            image.pixels[0]  # Load packed data before copying.
        sample = image.copy()
        sample.scale(tile - 4, tile - 4)
        pixels = np.empty((tile-4, tile-4, 4), dtype=np.float32)
        sample.pixels.foreach_get(pixels.ravel())
        bpy.data.images.remove(sample)
        x, y = index % side * tile, index // side * tile
        rgba[y:y+tile, x:x+tile] = np.pad(pixels, ((2, 2), (2, 2), (0, 0)), mode="edge")
    image = bpy.data.images.new("KNM albedo", size, size, alpha=True)
    image.pixels.foreach_set(rgba.ravel())
    return image, {key: (i % side * tile + 2, i // side * tile + 2, tile - 4)
                   for key, i in mapping.items()}


def rest_copy(source, rig):
    if source.type != "MESH" or source.find_armature() != rig:
        raise ValueError(f"{source.name} must be skinned to {rig.name}")
    obj = source.copy()
    bpy.context.scene.collection.objects.link(obj)
    obj.hide_set(False)
    obj.hide_viewport = False
    obj.modifiers.clear()
    # Evaluate the current shape-key mix before decimating. Pose matrices are
    # applied in game, once, in armature space.
    deps = bpy.context.evaluated_depsgraph_get()
    data = bpy.data.meshes.new_from_object(obj.evaluated_get(deps), preserve_all_data_layers=True, depsgraph=deps)
    obj.data = data
    data.transform(rig.matrix_world.inverted() @ obj.matrix_world)
    if not data.uv_layers.active or not data.polygons:
        raise ValueError(f"{source.name} needs faces and UVs")
    return obj


def skin(vertex, groups):
    weights = sorted(((g.weight, groups[g.group]) for g in vertex.groups
                      if g.group in groups and g.weight > 0), reverse=True)[:4]
    if not weights:
        raise ValueError(f"Unweighted vertex {vertex.index}")
    total = sum(w for w, _ in weights)
    values = [round(255 * w / total) for w, _ in weights]
    values[0] += 255 - sum(values)
    return struct.pack("<8B", *([b for _, b in weights] + [0]*(4-len(weights))),
                       *(values + [0]*(4-len(values))))


def geometry(parts, tiles, size, ratio, transform, bones):
    verts, weights, faces = bytearray(), bytearray(), bytearray()
    rows, positions, contacts = [], [], []
    for part in parts:
        part.modifiers.clear()
        if ratio < 1:
            mod = part.modifiers.new("LOD", "DECIMATE")
            mod.ratio = ratio
            mod.use_collapse_triangulate = True
        deps = bpy.context.evaluated_depsgraph_get()
        mesh = part.evaluated_get(deps).data
        mesh.calc_loop_triangles()
        uv = mesh.uv_layers.active.data
        groups = {g.index: bones[g.name] for g in part.vertex_groups if g.name in bones}
        mask = {g.name: g.index for g in part.vertex_groups}
        source, corners = {}, {}
        for tri in mesh.loop_triangles:
            x, y, span = tiles[part, tri.material_index]
            face = []
            for loop in tri.loops:
                v = mesh.loops[loop].vertex_index
                u0, v0 = uv[loop].uv
                u = round((x + span*min(1, max(0, u0))) * 65535 / size)
                t = round((size-y-span*min(1, max(0, v0))) * 65535 / size)
                key = (v, u, t)
                if key not in corners:
                    i = corners[key] = len(rows)
                    if i >= 65535:
                        return None
                    vertex = mesh.vertices[v]
                    pos = transform @ vertex.co
                    fixed = [round(axis*16) for axis in pos]
                    if any(n < -32768 or n > 32767 for n in fixed):
                        raise ValueError("Model exceeds 1/16 map coordinate range")
                    verts.extend(struct.pack("<hhhHH", *fixed, u, t))
                    weights.extend(skin(vertex, groups))
                    painted = {g.group: g.weight for g in vertex.groups}
                    freedom = round(255 * painted.get(mask.get("KN_Cloth"), 0))
                    leader = source.setdefault(v, i)
                    if leader == i and not freedom and painted.get(mask.get("KN_Body"), 0) > 0.5:
                        contacts.append(i)
                    positions.append(pos)
                    rows.append((leader, freedom))
                face.append(corners[key])
            faces.extend(struct.pack("<HHH", *face))
    active = sum(i == leader and freedom > 0 for i, (leader, freedom) in enumerate(rows))
    if active > 8192:
        raise ValueError("Paint at most 8192 moving cloth vertices per level")
    tree = KDTree(len(contacts)) if contacts else None
    if tree:
        for i in contacts:
            tree.insert(positions[i], i)
        tree.balance()
    cloth = bytearray()
    for leader, freedom in rows:
        body = tree.find(positions[leader])[1] if freedom and tree else 65535
        cloth.extend(struct.pack("<HBH", leader, freedom, body))
    nf = len(faces)//6
    return nf, active, struct.pack("<II", len(rows), nf) + verts + weights + faces + cloth


def export(args, rig, body, ref, animation_data):
    if args.hue:
        raise ValueError("Apply tints to the source albedo for high-detail exports")
    targets = [args.faces if args.faces is not None else 131072, *map(int, args.lod_faces.split(","))]
    if len(targets) != 3 or not 131072 >= targets[0] > targets[1] > targets[2] > 0:
        raise ValueError("Use descending close, medium and far face budgets up to 131072")
    if not 1 <= args.height <= 2047:
        raise ValueError("Height must be between 1 and 2047 map units")
    objects = [body] + [bpy.data.objects[name] for name in args.garment]
    if len(set(objects)) != len(objects):
        raise ValueError("Each object must be included once")
    parts = [rest_copy(obj, rig) for obj in objects]
    reference = parts[0] if ref == body else rest_copy(ref, rig)
    zs = [v.co.z for v in reference.data.vertices]
    scale = args.height / (max(zs)-min(zs))
    transform = Matrix.Diagonal((-scale, scale, scale, 1.0)) @ Matrix.Translation((0,0,-min(zs)))
    bones = list(rig.data.bones)
    indices = {b.name: i for i, b in enumerate(bones)}
    image, tiles = atlas(parts, args.texture_size)
    full = sum(len(p.vertices)-2 for part in parts for p in part.data.polygons)
    levels = []
    previous = 131073
    for budget in targets:
        if budget >= previous:
            continue
        ratio = min(1., budget / full)
        for _ in range(8):
            result = geometry(parts, tiles, args.texture_size, ratio, transform, indices)
            if result and 0 < result[0] <= budget:
                break
            ratio *= 0.80 if not result else 0.96
        else:
            raise ValueError(f"Cannot meet vertex and triangle limits at {budget} faces")
        previous, moving, data = result
        levels.append(data)
        print(f"LOD {len(levels)-1}: {previous} triangles, {moving} cloth particles")
    count, clips, poses = animation_data(args, rig, bones, transform, transform.inverted())
    texture = args.name + ".png"
    header = struct.pack("<8s4H32s", b"KNCRMD03", len(levels), round(args.height), len(bones), count, texture.encode())
    image.filepath_raw = str(args.out / texture)
    image.file_format = "PNG"
    image.save()
    (args.out / (args.name + ".knm")).write_bytes(header + b"".join(levels) + clips + poses)
    print(f"EXPORTED {args.name} with {len(bones)} bones and {count} shared clips")
