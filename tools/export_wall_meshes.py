"""Export seam-fitted wall relief from local War for the Overworld models.

Run in Blender background mode:
    blender -b --factory-startup --disable-autoexec -noaudio --python-exit-code 1 \
        --python tools/export_wall_meshes.py -- MODEL_DIRECTORY GAME_DIRECTORY \
        --theme-textures THEME_TEXTURE_DIRECTORY

The optional theme export also needs Pillow and NumPy in Blender's Python.
"""

import argparse
from io import BytesIO
from math import cos, pi, sin
from pathlib import Path
from random import Random
import struct
import sys
import tempfile

import bpy
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from mathutils.geometry import barycentric_transform


# The order matches the side layers of WallTextureLayer in engine_buckets.h.
ASSETS = (
    ("Wall Earth", "Earth Block 01.blend", 1),
    ("Wall Impenetrable", "Earth Block 4.blend", 1),
    ("Wall Granite Hero", "Earth Block 06.blend", -1),
)

HORIZONTAL_SEGMENTS = 3
HEIGHT_BANDS = 4
INNER_VERTICES = ((0.25, 1 / 3), (0.75, 1 / 3), (0.75, 2 / 3), (0.25, 2 / 3))


def encode_relief(samples, path):
    low = min(samples)
    span = max(samples) - low
    if span < 1e-5:
        raise ValueError(f"Wall face has no relief in {path}")
    # The loader consumes a signed offset in map units biased by 64.
    # A subtile is 256 units. Limit protrusion so opposing walls cannot meet.
    return bytes(round(44 + 72 * (sample - low) / span) for sample in samples)


def export_profile(path, outward):
    bpy.ops.wm.open_mainfile(filepath=str(path))
    vertices = []
    triangles = []
    for obj in sorted(bpy.context.scene.objects, key=lambda item: item.name):
        if obj.type != "MESH" or not obj.name.lower().startswith("walls"):
            continue
        mesh = obj.data
        mesh.calc_loop_triangles()
        base = len(vertices)
        triangles.extend(tuple(base + index for index in face.vertices) for face in mesh.loop_triangles)
        vertices.extend(obj.matrix_world @ vertex.co for vertex in mesh.vertices)
    if not triangles:
        raise ValueError(f"No wall geometry in {path}")

    tree = BVHTree.FromPolygons(vertices, triangles, all_triangles=True)
    y_min = min(vertex.y for vertex in vertices)
    y_max = max(vertex.y for vertex in vertices)
    z_min = min(vertex.z for vertex in vertices)
    z_max = max(vertex.z for vertex in vertices)
    # Exclude the corners of the source block. We reuse its face relief on
    # straight runs and join it to the game grid with undisplaced perimeter vertices.
    width = 0.7 * (y_max - y_min)
    left = (y_min + y_max - width) / 2
    origin = outward * (max(outward * vertex.x for vertex in vertices) + 1)
    direction = Vector((-outward, 0, 0))

    samples = []
    for band in range(HEIGHT_BANDS):
        for segment in range(HORIZONTAL_SEGMENTS):
            for u, v in INNER_VERTICES:
                y = left + width * (segment + u) / HORIZONTAL_SEGMENTS
                z = z_min + (z_max - z_min) * (band + 1 - v) / HEIGHT_BANDS
                point, _, _, _ = tree.ray_cast(Vector((origin, y, z)), direction)
                if point is None:
                    raise ValueError(f"Open wall face in {path} at y={y:.2f}, z={z:.2f}")
                samples.append(outward * point.x)

    print(f"Sampled {len(triangles)} source triangles in {path.parent.name}/{path.name}", flush=True)
    return encode_relief(samples, path)


def project_theme_model(path, object_name, top, output, connector=False, top_extent=0.6, full_wall_height=False,
                        diffuse_node="_Diffuse", top_limit=None):
    import numpy as np
    from PIL import Image

    bpy.ops.wm.open_mainfile(filepath=str(path))
    obj = bpy.context.scene.objects[object_name]
    mesh = obj.data
    mesh.calc_loop_triangles()
    vertices = [obj.matrix_world @ vertex.co for vertex in mesh.vertices]
    triangles = [tuple(triangle.vertices) for triangle in mesh.loop_triangles]
    tree = BVHTree.FromPolygons(vertices, triangles, all_triangles=True)
    uvs = mesh.uv_layers.active.data
    face_positions = [tuple(vertices[i] for i in face) for face in triangles]
    face_uvs = [
        tuple(Vector((*uvs[i].uv, 0)) for i in triangle.loops)
        for triangle in mesh.loop_triangles
    ]
    diffuse = mesh.materials[0].node_tree.nodes[diffuse_node].image
    with Image.open(BytesIO(diffuse.packed_file.data)) as image:
        source = np.array(image.convert("RGB"))

    x_min, x_max = min(v.x for v in vertices), max(v.x for v in vertices)
    if top:
        # Use the connector footprint or the requested square tile size.
        extent = max(abs(x_min), abs(x_max)) if connector else top_extent
        x_min, x_max = -extent, extent
        row_min, row_max = x_min, x_max
        origin = max(v.z for v in vertices) + 1
        if top_limit is not None:
            # Look down from just above the walking surface, under pillars and fences.
            origin = min(origin, min(v.z for v in vertices) + top_limit)
        direction = Vector((0, 0, -1))
    else:
        row_min, row_max = min(v.z for v in vertices), max(v.z for v in vertices)
        if not connector:
            # Fit every panel to the same slab width and masonry courses.
            # A few variants project past these dimensions at the arches.
            x_min, x_max = max(x_min, -1.8), min(x_max, 1.8)
            if not full_wall_height:
                row_min, row_max = max(row_min, 0), min(row_max, 4.1)
        origin = min(v.y for v in vertices) - 1
        direction = Vector((0, 1, 0))

    def hit(u, v):
        x = x_min + u * (x_max - x_min)
        row = row_max - v * (row_max - row_min)
        start = (x, row, origin) if top else (x, origin, row)
        return tree.ray_cast(Vector(start), direction)

    size = 512
    samples = np.zeros((size, size, 2), dtype=np.float32)
    coverage = np.zeros((size, size), dtype=bool)
    for row in range(size):
        for column in range(size):
            point, _, face, _ = hit((column + .5) / size, (row + .5) / size)
            if point is not None:
                uv = barycentric_transform(point, *face_positions[face], *face_uvs[face])
                samples[row, column] = (uv.x, uv.y)
                coverage[row, column] = True
    if not coverage.any():
        raise ValueError(f"No visible surface in {path}")

    height, width = source.shape[:2]
    x = samples[:, :, 0] * width - .5
    y = (1 - samples[:, :, 1]) * height - .5
    x0, y0 = np.floor(x).astype(int), np.floor(y).astype(int)
    wx, wy = (x - x0)[:, :, None], (y - y0)[:, :, None]
    upper = source[y0 % height, x0 % width] * (1 - wx) + source[y0 % height, (x0 + 1) % width] * wx
    lower = source[(y0 + 1) % height, x0 % width] * (1 - wx) + source[(y0 + 1) % height, (x0 + 1) % width] * wx
    rgb = np.rint(upper * (1 - wy) + lower * wy).astype(np.uint8)
    # Keep a dark matte at the inset's antialiased outline. Uncovered
    # corners show the earth in the game.
    rgb[~coverage] = (31, 27, 22)
    Image.fromarray(np.dstack((rgb, coverage.astype(np.uint8) * 255))).save(output)
    print(f"Projected {object_name} from {path.name} ({coverage.mean():.1%} texel coverage)", flush=True)

    if top:
        return None
    depth = []
    for band in range(HEIGHT_BANDS):
        for segment in range(HORIZONTAL_SEGMENTS):
            for u, v in INNER_VERTICES:
                point, _, _, _ = hit((segment + u) / HORIZONTAL_SEGMENTS, (HEIGHT_BANDS - 1 - band + v) / HEIGHT_BANDS)
                if point is None and not connector:
                    raise ValueError(f"Missing relief sample in {path} at band {band}, segment {segment}")
                depth.append(-point.y if point is not None else 0)
    return encode_relief(depth, path)


def export_wall_torch(path, mesh_output, texture_output):
    from PIL import Image, ImageChops

    bpy.ops.wm.open_mainfile(filepath=str(path))
    obj = bpy.context.scene.objects["Walltorch"]
    mesh = obj.data
    mesh.calc_loop_triangles()
    positions = [obj.matrix_world @ vertex.co for vertex in mesh.vertices]
    uvs = mesh.uv_layers.active.data
    wall = max(vertex.y for vertex in positions)
    rim = max(vertex.z for vertex in positions)
    cup = [vertex.y for vertex in positions if rim - vertex.z < .035]
    # One source subtile (1.2 Blender units) is 256 KeeperNexus units.
    scale = 256 / 1.2
    flame_forward = round((wall - (min(cup) + max(cup)) / 2) * scale)

    vertices = {}
    faces = []
    lamp = Vector((-.25, -.35, .9)).normalized()
    normal_matrix = obj.matrix_world.to_3x3().inverted().transposed()
    for triangle in mesh.loop_triangles:
        indices = []
        for index, loop in zip(triangle.vertices, triangle.loops):
            vertex = positions[index]
            u, v = uvs[loop].uv
            values = (
                round(vertex.x * scale), round((wall - vertex.y) * scale), round((vertex.z - rim) * scale),
                round(max(0.0, min(1.0, u)) * 65535), round(max(0.0, min(1.0, 1 - v)) * 65535),
            )
            indices.append(vertices.setdefault(values, len(vertices)))
        normal = (normal_matrix @ triangle.normal).normalized()
        shade = round(255 * (.64 + .36 * max(0, normal.dot(lamp))))
        faces.append(struct.pack("<HHHB", *indices, shade))
    if not 0 < len(vertices) <= 480 or not 0 < len(faces) <= 512:
        raise ValueError(f"Wall torch mesh exceeds the renderer's limits: {path}")
    payload = b"KNWTRCH1" + struct.pack("<HHH", len(vertices), len(faces), flame_forward)
    payload += b"".join(struct.pack("<hhhHH", *vertex) for vertex in vertices)
    payload += b"".join(faces)

    nodes = mesh.materials[0].node_tree.nodes
    with Image.open(BytesIO(nodes["_Diffuse"].image.packed_file.data)) as diffuse:
        with Image.open(BytesIO(nodes["_Emissive"].image.packed_file.data)) as glow:
            albedo = diffuse.convert("RGB")
            emissive = glow.convert("RGB").resize(albedo.size, Image.Resampling.LANCZOS)
            ImageChops.add(albedo, emissive).save(texture_output)
    with tempfile.NamedTemporaryFile(dir=mesh_output.parent, delete=False) as stream:
        staged = Path(stream.name)
        stream.write(payload)
    staged.replace(mesh_output)
    print(f"Exported {len(vertices)} vertices and {len(faces)} torch triangles from {path.name}", flush=True)


def model_part(obj, triangles, position, action=None, pose_count=25, u_span=1):
    mesh = obj.data
    uv_map = mesh.uv_layers.active.data
    indices = {}
    faces = []
    lamp = Vector((-.32, -.42, .85)).normalized()
    for tri in triangles:
        corners = []
        for vertex, loop in zip(tri.vertices, tri.loops):
            u, v = uv_map[loop].uv
            key = (vertex, round(max(0, min(1, u / u_span)) * 65535), round(max(0, min(1, 1 - v)) * 65535))
            corners.append(indices.setdefault(key, len(indices)))
        shade = round(255 * (.64 + .36 * max(0, tri.normal.dot(lamp))))
        faces.append(struct.pack("<HHHB", *corners, shade))
    if not 0 < len(indices) <= 4096 or not 0 < len(faces) <= 4096:
        raise ValueError(f"Unsupported model part size: {obj.name}")

    frames = []
    keys = mesh.shape_keys
    if keys is not None and action is not None:
        curve = action.layers[0].strips[0].channelbags[0].fcurves[0]
        first, last = action.frame_range
        saved_time = keys.eval_time
        for i in range(pose_count):
            keys.eval_time = curve.evaluate(first + (last - first) * i / (pose_count - 1))
            bpy.context.view_layer.update()
            evaluated = obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
            frames.append(b"".join(struct.pack("<hhh", *position(evaluated, evaluated.data.vertices[v]))
                                   for v, _, _ in indices))
        keys.eval_time = saved_time
        if all(frame == frames[0] for frame in frames):
            frames.clear()

    payload = bytearray(struct.pack("<HHH", len(indices), len(faces), len(frames)))
    for vertex, u, v in indices:
        payload.extend(struct.pack("<hhhHH", *position(obj, mesh.vertices[vertex]), u, v))
    payload.extend(b"".join(faces))
    payload.extend(b"".join(frames))
    print(f"Exported {len(faces)} triangles and {len(frames)} authored poses for {obj.name}", flush=True)
    return payload


def export_model_texture(material, output, emission_mask=False, coverage_output=None, coverage_alpha=False):
    from PIL import Image, ImageChops

    nodes = material.node_tree.nodes
    with Image.open(BytesIO(nodes["_Diffuse"].image.packed_file.data)) as source:
        if coverage_output or coverage_alpha:
            # Premultiply before filtering so transparent texels do not
            # contribute black to the visible edges in the game mipmaps.
            red, green, blue, coverage = source.convert("RGBA").convert("RGBa").resize(
                (512, 512), Image.Resampling.LANCZOS).split()
            albedo = Image.merge("RGB", (red, green, blue))
            if coverage_output:
                coverage.save(coverage_output)
            if coverage_alpha:
                albedo.putalpha(coverage)
        else:
            albedo = source.convert("RGB").resize((512, 512), Image.Resampling.LANCZOS)
    emissive = nodes.get("_Emissive")
    if emissive is not None and not coverage_alpha:
        with Image.open(BytesIO(emissive.image.packed_file.data)) as source:
            if emission_mask:
                albedo.putalpha(source.convert("L").resize(albedo.size, Image.Resampling.LANCZOS))
            elif any(link.from_node == emissive and link.to_socket.name == "Emission Color" for link in material.node_tree.links):
                albedo = ImageChops.add(albedo, source.convert("RGB").resize(albedo.size, Image.Resampling.LANCZOS))
    albedo.save(output)


def export_water_textures(path, directory):
    from PIL import Image

    bpy.ops.wm.open_mainfile(filepath=str(path))
    nodes = bpy.data.materials["WaterBLUE4Example"].node_tree.nodes

    def image_from_node(name):
        with Image.open(BytesIO(nodes[name].image.packed_file.data)) as source:
            return source.convert("RGB").resize((512, 512), Image.Resampling.LANCZOS)

    water = image_from_node("_MainTex")
    water.putalpha(image_from_node("_BumpMap").getchannel("R"))
    water.save(directory / "water-surface.png")
    image_from_node("_ShoreTex").save(directory / "water-foam.png")


def export_room_props(parts, textures, cutout_texture=None, u_span=1, coverage_alpha_textures=()):
    def position(obj, vertex):
        v = obj.matrix_world @ vertex.co
        return round(v.x * 194), round(-v.y * 194), round(v.z * 194)

    for path, name, texture, emission in parts:
        bpy.ops.wm.open_mainfile(filepath=str(path))
        obj = bpy.context.scene.objects[name]
        obj.data.calc_loop_triangles()
        yield model_part(obj, obj.data.loop_triangles, position, u_span=u_span)
        if texture:
            coverage = textures / f"{texture}-coverage.png" if texture == cutout_texture else None
            export_model_texture(obj.data.materials[0], textures / f"{texture}.png",
                emission_mask=emission, coverage_output=coverage, coverage_alpha=texture in coverage_alpha_textures)


def export_ceiling_profiles(terrain, output):
    """Fit the underside of each ceiling to the shared 3×3 subtile grid."""
    payload = bytearray(b"KNWROOF1")
    for variant in ("10A", "10B", "1"):
        path = terrain / "Natural Ceiling" / f"Natural Ceiling {variant}.blend"
        bpy.ops.wm.open_mainfile(filepath=str(path))
        obj = next(obj for obj in bpy.context.scene.objects if obj.type == "MESH")
        mesh = obj.data
        mesh.calc_loop_triangles()
        vertices = [obj.matrix_world @ vertex.co for vertex in mesh.vertices]
        tree = BVHTree.FromPolygons(vertices, [tuple(tri.vertices) for tri in mesh.loop_triangles], all_triangles=True)
        heights = []
        for row in range(3):
            for column in range(3):
                point, _, _, _ = tree.ray_cast(Vector((1.2 * (column - 1), 1.2 * (1 - row), -1)), Vector((0, 0, 1)))
                if point is None:
                    raise ValueError(f"Missing underside at {column},{row} in {path.name}")
                heights.append(point.z)
        high = max(v.z for v in vertices)
        # Preserve the existing traversal clearance and keep every grid edge
        # in place. The offsets only affect the centres of ceiling subtiles.
        payload.extend(round(max(0, min(96, (high - height) * 93))) for height in heights)
        print(f"Sampled WFTO underside {path.name}", flush=True)
    save_mesh(output, payload)


def export_treasury(models, output, textures):
    pieces = models / "Room Models" / "Room Pieces" / "Treasury"
    props = models / "Environment Models" / "Props"
    relief = b"".join(
        project_theme_model(pieces / f"Treas Wall 01{variant.upper()}.blend", f"treas_wall_01{variant}",
            False, textures / f"treasury-wall-{variant}.png", full_wall_height=True)
        for variant in "abc"
    )
    for variant, name in (("10a", "interior"), ("09a", "edge"), ("07a", "corner"), ("01", "single")):
        project_theme_model(pieces / f"Treas Floor {variant.upper()}.blend", f"treas_floor_{variant}",
            True, textures / f"treasury-floor-{name}.png", top_extent=1.8)

    parts = (
        (pieces / "Treas Connector.blend", "treas_connector", "treasury-trim", True),
        (pieces / "Treasury Light 1.blend", "treasury_light_1", None, False),
        (pieces / "Treasury Light 2.blend", "treasury_light_2", None, False),
        (props / "Goldpile Small.blend", "goldpile_medium", "treasury-gold", False),
        (props / "Goldpile Mid.blend", "goldpile_medium", None, False),
        (props / "Goldpile Large 1.blend", "goldpile_large_1", "treasury-gold-large", False),
    )
    save_mesh(output, b"KNWTRES1" + b"".join(export_room_props(parts, textures,
        coverage_alpha_textures=("treasury-gold", "treasury-gold-large"))) + relief)


def export_lair_and_pen(models, output, textures):
    pieces = models / "Room Models" / "Room Pieces"
    lair, pen = pieces / "Lair", pieces / "Slaughterpen"
    furniture = models / "Environment Models" / "Furniture"
    loose = models / "Remaining Models" / "Source Model Variants" / "Loose Meshes"
    pen_walls = ("sl_pen_wall_01a", "slaughter_pen_wall_b", "slaughter_pen_wall_c", "slaughter_pen_wall_d")
    relief = bytearray()
    for variant in "abcd":
        relief.extend(project_theme_model(lair / f"Lair Wall 01{variant.upper()}-Nolight.blend",
            f"lair_wall_01{variant}-nolight", False, textures / f"lair-wall-{variant}.png", full_wall_height=True))
    for variant, name in zip("abcd", pen_walls):
        relief.extend(project_theme_model(pen / f"Sl Pen Wall 01{variant.upper()}.blend",
            name, False, textures / f"pen-wall-{variant}.png", full_wall_height=True))
    for variant, name in zip(("10", "09", "07", "01"), ("interior", "edge", "corner", "single")):
        project_theme_model(loose / f"Lair Floor {variant}.blend", f"lair_floor_{variant}",
            True, textures / f"lair-floor-{name}.png", top_extent=1.8)
    for variant, name in zip(("10a", "09a", "07", "01"), ("interior", "edge", "corner", "single")):
        project_theme_model(pen / f"Sl Pen Floor {variant.upper()}.blend", f"sl_pen_floor_{variant}",
            True, textures / f"pen-floor-{name}.png", top_extent=1.8)
    parts = (
        (lair / "Lair Connector.blend", "lair_connector", "lair-wood", False),
        (lair / "Lair Support.blend", "lair_wooden_support_main", None, False),
        (lair / "Lair Light 1.blend", "lair_light_1", "lair-light", False),
        (furniture / "Lair Bed 01A.blend", "lair_bed_01a", "lair-bed", False),
        (furniture / "Lair Bed 01B.blend", "lair_bed_01b", None, False),
        (pen / "Sl Pen Connector.blend", "sl_pen_connector", "pen-wood", False),
        (pen / "Sl Pen Wall 01A.blend", "WFTO_Light", "pen-props", True),
        (pen / "Sl Pen Wall 01B.blend", "slaughter_pen_wall_prop_b", None, True),
        (pen / "Sl Pen Wall 01C.blend", "slaughter_pen_wall_prop_c", None, True),
        (pen / "Sl Pen Wall 01D.blend", "slaughter_pen_wall_prop_d", None, True),
        (models / "Environment Models" / "Props" / "Slaughterpen.blend", "sl_pen_house", None, True),
    )
    save_mesh(output, b"KNWLAIR1" + b"".join(export_room_props(parts, textures, cutout_texture="pen-props")) + relief)


def save_mesh(output, payload):
    with tempfile.NamedTemporaryFile(dir=output.parent, delete=False) as stream:
        staged = Path(stream.name)
        stream.write(payload)
    staged.replace(output)


def export_dungeon_heart(path, mesh_output, texture_directory):
    bpy.ops.wm.open_mainfile(filepath=str(path))
    parts = (("floor", "heart-floor"), ("steps", "heart-steps"), ("Cube_006", "heart-core"))
    floor = bpy.context.scene.objects["floor"]
    rim_height = min((floor.matrix_world @ v.co).z for v in floor.data.vertices
                     if max(abs(v.co.x), abs(v.co.y)) >= 8.99)

    def position(obj, vertex):
        point = obj.matrix_world @ vertex.co
        # The 18-unit floor fits a 3 by 3 KeeperNexus slab room.
        return round(point.x * 128), round(-point.y * 128), round((point.z - rim_height) * 128)

    payload = bytearray(b"KNWHART2")
    ground_vertices = []
    ground_faces = []
    for object_name, texture_name in parts:
        obj = bpy.context.scene.objects[object_name]
        mesh = obj.data
        mesh.calc_loop_triangles()
        if object_name != "Cube_006":
            start = len(ground_vertices)
            ground_vertices.extend(obj.matrix_world @ vertex.co for vertex in mesh.vertices)
            ground_faces.extend(tuple(start + v for v in tri.vertices) for tri in mesh.loop_triangles)
        action = bpy.data.actions["beating · Cube_006"] if object_name == "Cube_006" else None
        payload.extend(model_part(obj, mesh.loop_triangles, position, action))
        export_model_texture(mesh.materials[0], texture_directory / f"{texture_name}.png", emission_mask=action is not None)

    # Sample the static base and decorative steps for the room collision surface.
    ground = BVHTree.FromPolygons(ground_vertices, ground_faces, all_triangles=True)
    for y in range(49):
        for x in range(49):
            origin = Vector((-9 + x * 18 / 48, 9 - y * 18 / 48, 10))
            hit, _, _, _ = ground.ray_cast(origin, Vector((0, 0, -1)))
            height = round((hit.z - rim_height) * 128) if hit is not None else 0
            payload.extend(struct.pack("<h", height))

    save_mesh(mesh_output, payload)


def export_gateway(path, mesh_output, texture_directory):
    bpy.ops.wm.open_mainfile(filepath=str(path))
    obj = bpy.context.scene.objects["Evil_gateway"]
    mesh = obj.data
    mesh.calc_loop_triangles()
    bounds = [obj.matrix_world @ vertex.co for vertex in mesh.vertices]
    rim_height = min(v.z for v in bounds if max(abs(v.x), abs(v.y)) >= 5.39)

    def position(obj, vertex):
        v = obj.matrix_world @ vertex.co
        scale = 256 / 1.2
        return round(v.x * scale), round(-v.y * scale), round((v.z - rim_height) * scale)

    payload = bytearray(b"KNWGATE1")
    for name, texture in (("evil_gateway_floor", "gateway-floor"), ("evil_gateway_stones", "gateway-stones")):
        slot = mesh.materials.find(name)
        triangles = [tri for tri in mesh.loop_triangles if tri.material_index == slot]
        payload.extend(model_part(obj, triangles, position, bpy.data.actions["idle · Evil_gateway"],
            pose_count=17, u_span=2 if texture == "gateway-floor" else 1))
        export_model_texture(mesh.materials[slot], texture_directory / f"{texture}.png",
            emission_mask=texture == "gateway-stones")
    save_mesh(mesh_output, payload)


def clip_mesh_polygon(polygon, axis, bound, sign):
    if not polygon:
        return []
    clipped = []
    previous = polygon[-1]
    prev_dist = sign * (previous[axis] - bound)
    for vertex in polygon:
        distance = sign * (vertex[axis] - bound)
        if (prev_dist < 0) != (distance < 0):
            fraction = prev_dist / (prev_dist - distance)
            clipped.append(tuple(a + (b - a) * fraction for a, b in zip(previous, vertex)))
        if distance >= 0:
            clipped.append(vertex)
        previous, prev_dist = vertex, distance
    return clipped


def export_wall_panel(path, name, texture_path, wall_plane=0):
    bpy.ops.wm.open_mainfile(filepath=str(path))
    obj = bpy.context.scene.objects[name]
    mesh = obj.data
    mesh.calc_loop_triangles()
    points = [obj.matrix_world @ vertex.co for vertex in mesh.vertices]
    xmin, xmax = min(p.x for p in points), max(p.x for p in points)
    zmin, zmax = min(p.z for p in points), max(p.z for p in points)
    # Fit the authored panel to a three-subtile face and four masonry bands.
    # The setback places the original back surfaces inside the solid wall.
    positions = [((p.x - xmin) * 3 / (xmax - xmin),
                  (p.z - zmin) * 4 / (zmax - zmin), -(p.y - wall_plane) * 140 + 12) for p in points]
    uv = mesh.uv_layers.active.data
    light = Vector((-.32, -.56, .74)).normalized()
    faces = []
    for tri in mesh.loop_triangles:
        polygon = [(*positions[v], uv[i].uv.x / 2, 1 - uv[i].uv.y)
                   for v, i in zip(tri.vertices, tri.loops)]
        shade = round(255 * (.67 + .33 * max(0, tri.normal.dot(light))))
        faces.append((polygon, shade))
    if texture_path is not None:
        export_model_texture(mesh.materials[0], texture_path)

    payload = bytearray()
    for band in range(HEIGHT_BANDS):
        for segment in range(HORIZONTAL_SEGMENTS):
            vertices, triangles = {}, []
            for polygon, shade in faces:
                part = clip_mesh_polygon(polygon, 0, segment, 1)
                part = clip_mesh_polygon(part, 0, segment + 1, -1)
                part = clip_mesh_polygon(part, 1, band, 1)
                part = clip_mesh_polygon(part, 1, band + 1, -1)
                indices = []
                for x, z, depth, u, v in part:
                    key = (round((x - segment) * 256), round(depth), round((z - band) * 256),
                           round(max(0, min(1, u)) * 65535), round(max(0, min(1, v)) * 65535))
                    indices.append(vertices.setdefault(key, len(vertices)))
                for i in range(1, len(indices) - 1):
                    tri = (indices[0], indices[i], indices[i + 1])
                    if len(set(tri)) == 3:
                        triangles.append(struct.pack("<HHHB", *tri, shade))
            payload.extend(struct.pack("<HHH", len(vertices), len(triangles), 0))
            payload.extend(b"".join(struct.pack("<hhhHH", *vertex) for vertex in vertices))
            payload.extend(b"".join(triangles))
    print(f"Fitted {len(faces)} authored triangles from {path.name}", flush=True)
    return payload


def export_authored_walls(models, output, textures):
    theme = models / "Remaining Models" / "Dungeon Themes" / "Standard"
    rooms = models / "Room Models" / "Room Pieces"
    panels = [(theme / f"Green Th Wall {letter.upper()}.blend", f"green_th_wall_{letter}", "standard")
              for letter in "abcdef"]
    panels += [(rooms / "Treasury" / f"Treas Wall 01{letter.upper()}.blend", f"treas_wall_01{letter}", "treasury")
               for letter in "abc"]
    panels += [(rooms / "Lair" / f"Lair Wall 01{letter.upper()}-Nolight.blend", f"lair_wall_01{letter}-nolight", "lair")
               for letter in "abcd"]
    for letter, name in zip("ABCD", ("sl_pen_wall_01a", "slaughter_pen_wall_b",
                                    "slaughter_pen_wall_c", "slaughter_pen_wall_d")):
        panels.append((rooms / "Slaughterpen" / f"Sl Pen Wall 01{letter}.blend", name, "pen"))

    textures.mkdir(parents=True, exist_ok=True)
    payload = bytearray(b"KNWPANEL")
    exported_materials = set()
    for path, name, material in panels:
        texture_path = None if material in exported_materials else textures / f"panel-{material}.png"
        payload.extend(export_wall_panel(path, name, texture_path))
        exported_materials.add(material)

    bpy.ops.wm.open_mainfile(filepath=str(theme / "Green Th Connector.blend"))
    connector = bpy.context.scene.objects["green_th_connector"]
    connector.data.calc_loop_triangles()

    def fit_connector(obj, vertex):
        p = obj.matrix_world @ vertex.co
        return round(p.x * 178), round(-p.y * 178), round(p.z * 1024 / 4.2)

    payload.extend(model_part(connector, connector.data.loop_triangles, fit_connector))
    export_model_texture(connector.data.materials[0], textures / "panel-connector.png")
    save_mesh(output, payload)


def export_work_rooms(models, output, textures):
    pieces = models / "Room Models" / "Room Pieces"
    furniture = models / "Environment Models" / "Furniture"
    textures.mkdir(parents=True, exist_ok=True)
    payload = bytearray(b"KNWROOM1")
    # Ordered as Training Room, Library, Workshop, matching RoomTerrainKit.
    for theme, walls, floors in (
        ("Barracks", [(f"Barracks Wall {c.upper()}", f"barracks_wall_{c}") for c in "abde"],
            [("10", "barracks_floor_10"), ("6", "barracks_floor_6"), ("7", "barracks_floor_7"), ("1", "barracks_floor_1")]),
        ("Archives", [(f"Archives Wall 01{c.upper()}", f"wall_{c}") for c in "abcd"],
            [(n, f"archives_floor_{n}") for n in ("10", "09", "07", "01")]),
        ("Foundry", [(f"Foundry Wall 01{c.upper()}", o) for c, o in zip("abcd",
            ("foundry_wall_01a", "foundry_wall_01b", "wall_furnace", "wall_demon"))],
            [("10A", "floor_10a"), ("9A", "floor_9a"), ("07", "floor_7"), ("01", "floor_1")]),
    ):
        prefix = theme.lower()
        sources = pieces / theme
        for index, (file, model) in enumerate(walls):
            texture = textures / f"panel-{prefix}.png" if index == 0 else None
            payload.extend(export_wall_panel(sources / f"{file}.blend", model, texture))
        for (file, model), pattern in zip(floors, ("interior", "edge", "corner", "single")):
            project_theme_model(sources / f"{theme} Floor {file}.blend", model, True,
                textures / f"{prefix}-floor-{pattern}.png", top_extent=1.8)

    connectors = tuple((pieces / theme / f"{theme} Connector.blend", f"{theme.lower()}_connector", None, False)
                       for theme in ("Barracks", "Archives", "Foundry"))
    payload.extend(b"".join(export_room_props(connectors, textures, u_span=2)))
    furnishings = (
        (furniture / "Barracks.blend", "base", "barracks-dummy", False),
        (furniture / "Barracks.blend", "dummy", None, False),
        (furniture / "Barracks Rack A.blend", "barracks_rack_a", "barracks-rack", False),
        (furniture / "Barracks Rack B.blend", "barracks_rack_b", None, False),
        *((pieces / "Archives" / f"Archives Wall 01{c.upper()}.blend", f"wall_prop_{c}",
           "archives-shelf" if c == "a" else None, False) for c in "abcd"),
        (furniture / "Foundry A.blend", "foundry_anvil_01a", "foundry-anvil", False),
        (furniture / "Foundry B.blend", "foundry_anvil_01b", None, False),
        (furniture / "Foundry C.blend", "foundry_table_01a", None, False),
        (pieces / "Foundry" / "Foundry Wall 01C.blend", "furnace", "foundry-furnace", False),
        (pieces / "Foundry" / "Foundry Wall 01C.blend", "foundry_wall_c_furnace", "foundry-fire", False),
    )
    payload.extend(b"".join(export_room_props(furnishings, textures,
        coverage_alpha_textures=("foundry-furnace", "foundry-fire"))))
    save_mesh(output, payload)


# Ordered as the Prison, Torture Chamber, Graveyard, Temple and Barracks kits in
# engine_render.c. Each gives four wall panels, the floor tiles projected as
# interior, edge, corner and single slab, and the connector.
EXTRA_ROOMS = (
    ("Prison", [(f"Prison Wall {c}", f"prison_wall_{c.lower()}") for c in "ABCD"],
        [("Prison Floor 1", "prison_floor_1"), ("Prison Floor 9A", "floor_9a"),
         ("Prison Floor 7", "floor_12"), ("Prison Floor 1", "prison_floor_1")],
        ("Prison Connector", "prison_connector", "prison-props")),
    ("Torture Chamber", [("Torture Chamber Wall A", "wall_a")] + [
        (f"Torture Chamber Wall {c}", f"torture_chamber_wall_{c.lower()}") for c in "BCD"],
        [(f"Torture Chamber Floor {n}", f"torture_chamber_floor_{n.lower()}") for n in ("10A", "9A", "7A", "1")],
        ("Torture Chamber Connector", "torture_chamber_connector", "torture-connector")),
    ("Crypt", [(f"Crypt Wall {c}", f"crypt_wall_{c.lower()}") for c in "ABCD"],
        [(f"Crypt Floor {n}", f"crypt_floor_{n.lower()}") for n in ("10A", "9A", "7", "1")],
        ("Crypt Connector", "crypt_connector", None)),
    ("Sanctuary", [(f"Sanctuary Wall {c}", f"sanctuary_wall_{c.lower()}") for c in "ABCD"],
        [(f"Sanctuary Floor {n}", f"sanctuary_floor_{n.lower()}") for n in ("10A", "9A", "7", "1")],
        ("Sanctuary Connector", "sanctuary_connector", "sanctuary-props")),
    ("Garrison", [(f"Garrison Wall {c}", f"garrison_wall_{c.lower()}") for c in "ABCD"],
        [(f"Garrison Floor {n}", f"garrison_floor_{n.lower()}") for n in ("10", "9A", "7", "1")],
        ("Garrison Connector", "garrison_connector", None)),
    ("Alchemy Lab", [(f"Alch Lab Wall {c}", f"wall_{c.lower()}") for c in "ABCD"],
        [(f"Alch Lab Floor {n}", f"alch_lab_floor_{n.lower()}") for n in ("10A", "9A", "7A", "1")],
        ("Alch Lab Connector", "alch_lab_connector", None)),
)
BRIDGES = (
    ("Wooden Bridge", "bridge-wood", [(f"W Bridge {n}", f"w_bridge_{n.lower()}") for n in ("10A", "9A", "7A", "1")]),
    ("Stone Bridge", "bridge-stone", [(f"Stone Bridge {n}", f"stone_bridge_{n.lower()}") for n in ("10A", "9A", "7", "1")]),
)


def fill_floor_gaps(path, colour):
    """Show a dark pool through the open grates instead of the earth matte."""
    from PIL import Image
    with Image.open(path) as image:
        rgba = image.convert("RGBA")
    import numpy as np
    pool = Image.new("RGBA", rgba.size, colour + (255,))
    pixels = np.array(Image.alpha_composite(pool, rgba))
    # The grate openings are blank white in the source texture.
    pixels[pixels[..., :3].min(axis=2) > 190, :3] = colour
    Image.fromarray(pixels).save(path)


def export_extra_rooms(models, output, textures):
    pieces = models / "Room Models" / "Room Pieces"
    textures.mkdir(parents=True, exist_ok=True)
    payload = bytearray(b"KNWROOM2")
    patterns = ("interior", "edge", "corner", "single")
    for folder, walls, floors, _ in EXTRA_ROOMS:
        prefix = folder.split()[0].lower()
        for index, (file, model) in enumerate(walls):
            texture = textures / f"panel-{prefix}.png" if index == 0 else None
            payload.extend(export_wall_panel(pieces / folder / f"{file}.blend", model, texture))
        for (file, model), pattern in zip(floors, patterns):
            project_theme_model(pieces / folder / f"{file}.blend", model, True,
                textures / f"{prefix}-floor-{pattern}.png", top_extent=1.8, top_limit=1.6)
            if prefix == "sanctuary" and pattern == "interior":
                fill_floor_gaps(textures / f"{prefix}-floor-{pattern}.png", (58, 7, 7))
    for folder, prefix, floors in BRIDGES:
        for (file, model), pattern in zip(floors, patterns):
            project_theme_model(pieces / folder / f"{file}.blend", model, True,
                textures / f"{prefix}-floor-{pattern}.png", top_extent=1.8)

    # Connectors sharing the wall material use its halved U like the panels.
    for folder, _, _, (file, model, texture) in EXTRA_ROOMS:
        payload.extend(b"".join(export_room_props(((pieces / folder / f"{file}.blend", model, texture, False),),
            textures, u_span=1 if texture else 2)))
    furnishings = (
        *((pieces / "Garrison" / f"Garrison Decor {c}.blend", f"garrison_decor_{c.lower()}",
           "garrison-decor" if c == "A" else None, False) for c in "ADEF"),
        *((pieces / "Prison" / f"Prison Floor Clutter {c}.blend", f"prison_floor_clutter_{c.lower()}", None, False)
          for c in "ABCD"),
        (pieces / "Crypt" / "Crypt Bon A.blend", "crypt_bon_a", "crypt-bones", False),
        (pieces / "Crypt" / "Crypt Bon B.blend", "crypt_bon_b", None, False),
    )
    # The torture clutter shares the wall material, so it uses the halved U too.
    torture = tuple((pieces / "Torture Chamber" / f"T Chamber Clutter {n}.blend", f"t_chamber_clutter_{n}", None, False)
                    for n in "123")
    payload.extend(b"".join(export_room_props(furnishings[:8], textures)))
    payload.extend(b"".join(export_room_props(torture, textures, u_span=2)))
    payload.extend(b"".join(export_room_props(furnishings[8:], textures)))
    furniture = models / "Environment Models" / "Furniture"
    alchemy = (
        *((pieces / "Alchemy Lab" / f"Alch Lab Wall {c}.blend", f"clutter_{c.lower()}",
           "alchemy-clutter" if c == "A" else None, False) for c in "ABCD"),
        (furniture / "Alchemylab A.blend", "cauldron", "alchemy-cauldron", False),
    )
    payload.extend(b"".join(export_room_props(alchemy, textures)))
    save_mesh(output, payload)


# Name, file/object pairs for the four wall variants, floor variants, and optional connector.
NEXUS_ROOMS = (
    ("Arena", "arena",
     [(f"Arena Wall {letter}", f"wall_{letter.lower()}", "arena-wall") for letter in "ABCD"],
     [("Arena Floor 10A", "arena_floor_10a"), ("Arena Floor 9A", "floor_9a"),
      ("Arena Floor 7", "offset"), ("Arena Floor 1", "arena_floor_1")],
     ("Arena Connector", "arena_connector")),
    ("Beast Den", "beast-den",
     [(f"Bpen Wall {letter}", f"bpen_wall_{letter.lower()}",
       "beast-den-wall" if letter in "AB" else "beast-den-wall-alt") for letter in "ABCD"],
     [(f"Bpen Floor {num}", f"bpen_floor_{num.lower()}") for num in ("10", "9A", "7", "1")],
     None),
    ("Spirit Chamber", "spirit-chamber",
     [("Spirit Chamber Wall A", "head_a", "spirit-chamber-wall-alt")]
     + [(f"Spirit Chamber Wall {letter}", f"spirit_chamber_wall_{letter.lower()}", "spirit-chamber-wall")
        for letter in "BCD"],
     [(f"Spirit Chamber Floor {num}", f"spirit_chamber_floor_{num.lower()}") for num in ("10", "9A", "7", "1")],
     ("Spirit Chamber Connector", "spirit_chamber_connector")),
    ("Tavern", "tavern",
     [(f"Tavern Wall {letter}", f"wall_{letter.lower()}", "tavern-wall") for letter in "ABCD"],
     [(f"Tavern Floor {num}", f"tavern_floor_{num.lower()}") for num in ("10A", "9A", "7", "1")],
     ("Tavern Connector", "tavern_connector")),
)

NEXUS_FLOOR_PATTERNS = ("interior", "edge", "corner", "single")
# GPU array layers after the two bridge materials, in engine_buckets.h order.
NEXUS_ROOM_TEXTURES = (
    "arena-wall", "beast-den-wall", "beast-den-wall-alt", "spirit-chamber-wall", "spirit-chamber-wall-alt", "tavern-wall",
    *(f"{theme}-floor-{pattern}" for _, theme, _, _, _ in NEXUS_ROOMS for pattern in NEXUS_FLOOR_PATTERNS),
    "arena-connector", "spirit-chamber-connector", "tavern-connector", "tavern-table", "nexus-cauldron",
)


def export_nexus_rooms(models, output, textures):
    from PIL import Image, ImageOps

    pieces = models / "Room Models" / "Room Pieces"
    textures.mkdir(parents=True, exist_ok=True)
    payload = bytearray(b"KNWNXRM2")
    exported_wall_textures = set()
    for folder, prefix, walls, floors, _ in NEXUS_ROOMS:
        for file, model, material in walls:
            texture = None if material in exported_wall_textures else textures / f"{material}.png"
            payload.extend(export_wall_panel(pieces / folder / f"{file}.blend", model, texture))
            exported_wall_textures.add(material)
        for (file, model), pattern in zip(floors, NEXUS_FLOOR_PATTERNS):
            path = textures / f"{prefix}-floor-{pattern}.png"
            project_theme_model(pieces / folder / f"{file}.blend", model, True, path, top_extent=1.8, top_limit=1.6)
            if prefix == "arena" and pattern in ("edge", "corner"):
                # These elevated pieces have openings. Put the authored Arena
                # dirt underneath and align the trim with the floor shader.
                with Image.open(path) as source, Image.open(textures / "arena-floor-interior.png") as ground:
                    trim = ImageOps.mirror(source)
                    if pattern == "corner":
                        trim = ImageOps.flip(trim)
                    floor = Image.alpha_composite(ground, trim)
                floor.save(path)

    for folder, prefix, _, _, connector in NEXUS_ROOMS:
        if connector is None:
            payload.extend(struct.pack("<HHH", 0, 0, 0))
            continue
        file, model = connector
        payload.extend(b"".join(export_room_props(
            ((pieces / folder / f"{file}.blend", model, f"{prefix}-connector", False),), textures)))

    # The prop materials repeat horizontally on their original meshes, with U reaching nearly 2.
    # Keep the whole span in the fixed-point mesh and restore it at draw time.
    spirit = models / "Environment Models" / "Props" / "Spiritchamber A.blend"
    props = (
        (spirit, "pillar", None, False),
        (spirit, "shaft", None, False),
        (pieces / "Tavern" / "Tavern Table A.blend", "tavern_table_a", "tavern-table", False),
        (models / "Environment Models" / "Furniture" / "Alchemylab A.blend", "cauldron", "nexus-cauldron", False),
    )
    payload.extend(b"".join(export_room_props(props, textures, u_span=2)))
    save_mesh(output, payload)
    atlas = Image.new("RGBA", (512, 512 * len(NEXUS_ROOM_TEXTURES)))
    for index, name in enumerate(NEXUS_ROOM_TEXTURES):
        with Image.open(textures / f"{name}.png") as source:
            atlas.paste(source.convert("RGBA"), (0, 512 * index))
    with tempfile.NamedTemporaryFile(dir=output.parent, delete=False) as stream:
        staged = Path(stream.name)
        atlas.save(stream, format="PNG")
    staged.replace(output.with_name("nexus-room-materials.png"))


def export_archives_decor(models, output, textures):
    kit = models / "Room Models" / "Room Kits" / "Archives.blend"
    bpy.ops.wm.open_mainfile(filepath=str(kit))
    textures.mkdir(parents=True, exist_ok=True)
    study = bpy.context.scene.objects["archives_prop_a"]
    export_model_texture(study.data.materials[0], textures / "archives-study.png", emission_mask=False)

    def position(obj, vertex):
        v = obj.matrix_world @ vertex.co
        # Undo the display grid in the kit. Keep the authored height above the floor.
        centre = obj.matrix_world.translation
        return round((v.x - centre.x) * 194), round((centre.y - v.y) * 194), round(v.z * 194)

    payload = bytearray(b"KNWARCH1")
    for name in (study.name, *(f"archives_clutter_{c}" for c in "abcd")):
        obj = bpy.context.scene.objects[name]
        obj.data.calc_loop_triangles()
        payload.extend(model_part(obj, obj.data.loop_triangles, position))
    save_mesh(output, payload)


def export_foundry_decor(models, output):
    furniture = models / "Environment Models" / "Furniture"
    pieces = [("Foundry D", "foundry_table_01b")]
    pieces.extend((f"Foundry Clutter {i}", f"foundry_clutter_{i}") for i in range(1, 5))
    payload = bytearray(b"KNWFRY01")
    for name, model in pieces:
        bpy.ops.wm.open_mainfile(filepath=str(furniture / f"{name}.blend"))
        obj = bpy.context.scene.objects[model]
        bounds = [obj.matrix_world @ Vector(corner) for corner in obj.bound_box]
        centre_x = (min(v.x for v in bounds) + max(v.x for v in bounds)) / 2
        centre_y = (min(v.y for v in bounds) + max(v.y for v in bounds)) / 2
        floor = min(v.z for v in bounds)

        def position(obj, vertex):
            v = obj.matrix_world @ vertex.co
            return round((v.x - centre_x) * 194), round((centre_y - v.y) * 194), round((v.z - floor) * 194)

        obj.data.calc_loop_triangles()
        payload.extend(model_part(obj, obj.data.loop_triangles, position))
    save_mesh(output, payload)


def surface_mesh_sections(triangles, rows):
    for row in range(rows):
        for column in range(3):
            indices = {}
            faces = []
            for polygon, shade in triangles:
                part = polygon
                for axis, boundary in enumerate((column, row)):
                    part = clip_mesh_polygon(part, axis, boundary, 1)
                    part = clip_mesh_polygon(part, axis, boundary + 1, -1)
                corners = []
                for x, y, depth, u, v in part:
                    vertex = (round((x - column) * 256), round((y - row) * 256), round(depth),
                              round(max(0, min(1, u)) * 65535), round(max(0, min(1, v)) * 65535))
                    corners.append(indices.setdefault(vertex, len(indices)))
                for i in range(1, len(corners) - 1):
                    tri = (corners[0], corners[i], corners[i + 1])
                    if len(set(tri)) == 3:
                        faces.append(struct.pack("<HHHB", *tri, shade))
            yield struct.pack("<HHH", len(indices), len(faces), 0) + b"".join(
                struct.pack("<hhhHH", *vertex) for vertex in indices) + b"".join(faces)


def ore_nuggets(directory):
    nuggets = []
    for name in ("Gold Top A", "Gold Top B", "Gold Top Cross A", "Gold Top Cross C"):
        bpy.ops.wm.open_mainfile(filepath=str(directory / f"{name}.blend"))
        obj = bpy.context.scene.objects["high"]
        mesh = obj.data
        mesh.calc_loop_triangles()
        parents = list(range(len(mesh.vertices)))

        def root(index):
            while parents[index] != index:
                index = parents[index]
            return index

        by_position = {}
        for vertex in mesh.vertices:
            key = tuple(round(c, 5) for c in vertex.co)
            neighbor = by_position.setdefault(key, vertex.index)
            parents[root(vertex.index)] = root(neighbor)
        for edge in mesh.edges:
            a, b = edge.vertices
            parents[root(a)] = root(b)
        groups = {}
        uv = mesh.uv_layers.active.data
        for face in mesh.loop_triangles:
            triangle = [(*(obj.matrix_world @ mesh.vertices[v].co), uv[l].uv.x, 1 - uv[l].uv.y)
                        for v, l in zip(face.vertices, face.loops)]
            groups.setdefault(root(face.vertices[0]), []).append(triangle)
        for triangles in groups.values():
            vertices = [v for triangle in triangles for v in triangle]
            low = [min(v[axis] for v in vertices) for axis in range(3)]
            high = [max(v[axis] for v in vertices) for axis in range(3)]
            width = max(high[0] - low[0], high[1] - low[1])
            cx, cy = (high[0] + low[0]) / 2, (high[1] + low[1]) / 2
            nuggets.append([
                [((x - cx) / width, (y - cy) / width, (z - low[2]) / (high[2] - low[2]), u, v)
                 for x, y, z, u, v in face]
                for face in triangles
            ])
    return nuggets


def scatter_ore(nuggets, rows, seed):
    rng = Random(seed)
    # A few larger nodules anchor each pattern. Leave enough room around
    # each one to prevent their exposed faces from crossing the slab edge.
    placed = []
    lamp = Vector((-.45, .30, 1)).normalized()
    triangles = []
    for i in range(8 if rows == 4 else 7):
        size = rng.uniform(.55, .72) if i < 2 else rng.uniform(.23, .51)
        radius = .62 * size
        margin = radius + .055
        for _ in range(64):
            cx, cy = rng.uniform(margin, 3 - margin), rng.uniform(margin, rows - margin)
            if all((cx - x)**2 + (cy - y)**2 > (radius + other + .13)**2 for x, y, other in placed):
                break
        else:
            raise ValueError(f"Cannot fit {rows}-row ore pattern {seed}")
        placed.append((cx, cy, radius))
        angle = rng.uniform(0, 2 * pi)
        c, s = cos(angle), sin(angle)
        depth = size * rng.uniform(90, 151)
        for face in rng.choice(nuggets):
            points = [(cx + (c * x - s * y) * size, cy - (s * x + c * y) * size, (z - .43) * depth + 10, u, v)
                      for x, y, z, u, v in face]
            a, b, d = (Vector((p[0], -p[1], p[2] / 256)) for p in points)
            normal = (b - a).cross(d - a).normalized()
            shade = round(255 * (.63 + .37 * max(0, normal.dot(lamp))))
            clipped = clip_mesh_polygon(points, 2, -20, 1)
            if len(clipped) >= 3:
                triangles.append((clipped, shade))
    return surface_mesh_sections(triangles, rows)


def export_gold_deposits(directory, output, texture_directory):
    nuggets = ore_nuggets(directory)
    payload = bytearray(b"KNWGOLD1")
    for variant in range(7):
        payload.extend(b"".join(scatter_ore(nuggets, 4 if variant < 3 else 3, 1121 + variant*37)))
    export_model_texture(bpy.context.scene.objects["high"].data.materials[0], texture_directory / "gold-deposit.png")
    save_mesh(output, payload)
    print(f"Fitted {len(nuggets)} WFTO nuggets into three exposed face and four cap patterns", flush=True)


def export_resource_surfaces(models, output, textures):
    from PIL import Image

    terrain = models / "Remaining Models" / "Terrain"
    textures.mkdir(parents=True, exist_ok=True)
    export_gold_deposits(terrain / "Gold", output.with_name("gold-deposits.dat"), textures)

    def packed_image(material, node):
        image = material.node_tree.nodes[node].image
        with Image.open(BytesIO(image.packed_file.data)) as source:
            return source.convert("RGB").resize((512, 512), Image.Resampling.LANCZOS)

    obsidian = terrain / "Wall Obsidian"
    wall = obsidian / "Earth Block 1.blend"
    payload = bytearray(b"KNWOBS01")
    payload.extend(export_wall_panel(wall, "walls_n", None, wall_plane=-1.8))
    packed_image(bpy.context.scene.objects["walls_n"].data.materials[0], "_MainDiffuse").save(textures / "obsidian-wall.png")

    cap = obsidian / "Impenetrable Rock Top 10E.blend"
    name = "impenetrable_rock_top_10e"
    project_theme_model(cap, name, True, textures / "obsidian-top.png", top_extent=1.8, diffuse_node="_MainDiffuse")
    obj = bpy.context.scene.objects[name]
    mesh = obj.data
    mesh.calc_loop_triangles()
    uv = mesh.uv_layers.active.data
    triangles = []
    for face in mesh.loop_triangles:
        points = [obj.matrix_world @ mesh.vertices[i].co for i in face.vertices]
        triangles.append(([(p.x/1.2+1.5, -p.y/1.2+1.5, p.z*105, uv[l].uv.x, 1-uv[l].uv.y)
                           for p, l in zip(points, face.loops)], 242))
    payload.extend(b"".join(surface_mesh_sections(triangles, 3)))
    packed_image(mesh.materials[0], "_MainDiffuse").save(textures / "obsidian-cap.png")
    save_mesh(output, payload)

    bpy.ops.wm.open_mainfile(filepath=str(terrain / "Lava Tiles" / "Lava Ditch 10.blend"))
    material = bpy.data.materials["ditch_lava"]
    lava = packed_image(material, "_MainTex")
    lava.putalpha(packed_image(material, "_Emissive").convert("L"))
    lava.save(textures / "lava.png")

    props = models / "Environment Models" / "Props"
    for file, object_name, texture in (
        ("Goldpile Small", "goldpile_medium", "treasury-gold"),
        ("Goldpile Large 1", "goldpile_large_1", "treasury-gold-large"),
    ):
        bpy.ops.wm.open_mainfile(filepath=str(props / f"{file}.blend"))
        export_model_texture(bpy.context.scene.objects[object_name].data.materials[0],
            textures / f"{texture}.png", coverage_alpha=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("models", type=Path)
    parser.add_argument("game_directory", type=Path)
    parser.add_argument("--theme-textures", type=Path, help="Export the player Standard wall and floor textures to this directory")
    parser.add_argument("--treasury", action="store_true", help="Also export the Treasury room kit")
    parser.add_argument("--lair-and-pen", action="store_true", help="Also export the Lair and Slaughterpen kits")
    parser.add_argument("--ceilings", action="store_true", help="Export the WFTO Natural Ceiling relief profiles")
    parser.add_argument("--authored-walls", type=Path, metavar="TEXTURE_DIRECTORY",
        help="Export the WFTO wall panel and connector triangles and their UV textures")
    parser.add_argument("--work-rooms", type=Path, metavar="TEXTURE_DIRECTORY",
        help="Export the Barracks, Archives and Foundry geometry and textures")
    parser.add_argument("--extra-rooms", type=Path, metavar="TEXTURE_DIRECTORY",
        help="Export the Prison, Torture Chamber, Crypt, Sanctuary, Garrison and bridge kits")
    parser.add_argument("--nexus-rooms", type=Path, metavar="TEXTURE_DIRECTORY",
        help="Export the Arena, Beast Den, Spirit Chamber and Tavern, plus corrected Cauldron UVs")
    parser.add_argument("--archives-decor", action="store_true", help="Export WFTO Archives study and clutter meshes")
    parser.add_argument("--foundry-decor", action="store_true", help="Export the Foundry table and four clutter meshes")
    parser.add_argument("--resource-surfaces", type=Path, metavar="TEXTURE_DIRECTORY",
        help="Export gold, Obsidian gem rock and lava surfaces")
    args = parser.parse_args(sys.argv[sys.argv.index("--") + 1:])
    terrain = (args.models / "Remaining Models" / "Terrain").resolve()
    out = (args.game_directory / "fxdata" / "wall-meshes.dat").resolve()
    if not out.parent.is_dir():
        parser.error(f"Game data directory does not exist: {out.parent}")
    if args.authored_walls or args.work_rooms or args.extra_rooms or args.nexus_rooms or args.archives_decor or args.foundry_decor or args.resource_surfaces:
        if args.theme_textures or args.treasury or args.lair_and_pen or args.ceilings:
            parser.error("The wall-panel and work-room exports use separate mesh and texture files")
        if args.authored_walls:
            export_authored_walls(args.models.resolve(), out.with_name("wall-panels.dat"), args.authored_walls.resolve())
        if args.work_rooms:
            export_work_rooms(args.models.resolve(), out.with_name("work-rooms.dat"), args.work_rooms.resolve())
        if args.extra_rooms:
            export_extra_rooms(args.models.resolve(), out.with_name("extra-rooms.dat"), args.extra_rooms.resolve())
        if args.nexus_rooms:
            export_nexus_rooms(args.models.resolve(), out.with_name("nexus-rooms.dat"), args.nexus_rooms.resolve())
        if args.archives_decor:
            export_archives_decor(args.models.resolve(), out.with_name("archives-decor.dat"), out.parent / "models")
        if args.foundry_decor:
            export_foundry_decor(args.models.resolve(), out.with_name("foundry-decor.dat"))
        if args.resource_surfaces:
            export_resource_surfaces(args.models.resolve(), out.with_name("obsidian.dat"), args.resource_surfaces.resolve())
        return
    if (args.treasury or args.lair_and_pen) and not args.theme_textures:
        parser.error("Room kit export requires --theme-textures")
    if args.ceilings:
        export_ceiling_profiles(terrain, out.with_name("ceilings.dat"))
    profiles = b"".join(
        export_profile(terrain / folder / name, outward) for folder, name, outward in ASSETS
    )
    magic = b"KNWMESH1"
    if args.theme_textures:
        theme = terrain.parent / "Dungeon Themes" / "Standard"
        args.theme_textures.mkdir(parents=True, exist_ok=True)
        for variant in "abcdef":
            name = "standard-wall.png" if variant == "a" else f"standard-wall-{variant}.png"
            profiles += project_theme_model(theme / f"Green Th Wall {variant.upper()}.blend",
                f"green_th_wall_{variant}", False, args.theme_textures / name)
        project_theme_model(theme / "Standard Topper.blend", "Standard_Topper",
            True, args.theme_textures / "standard-topper.png")
        connector = theme / "Green Th Connector.blend"
        profiles += project_theme_model(connector, "green_th_connector", False,
            args.theme_textures / "standard-connector-side.png", connector=True)
        project_theme_model(connector, "green_th_connector", True,
            args.theme_textures / "standard-connector-top.png", connector=True)
        for variant in "ab":
            project_theme_model(theme / f"Green Th Floor {variant.upper()}.blend", f"green_th_floor_{variant}",
                True, args.theme_textures / f"standard-floor-{variant}.png", top_extent=1.8)
        export_wall_torch(terrain.parent / "Effects" / "Walltorch.blend", out.with_name("walltorch.dat"),
            args.theme_textures / "wall-torch.png")
        export_dungeon_heart(args.models / "Environment Models" / "Props" / "Heart of Gold.blend",
            out.with_name("dungeon-heart.dat"), args.theme_textures)
        export_gateway(args.models / "Environment Models" / "Props" / "Underworld Gateway.blend",
            out.with_name("underworld-gateway.dat"), args.theme_textures)
        export_gold_deposits(terrain / "Gold", out.with_name("gold-deposits.dat"), args.theme_textures)
        export_water_textures(terrain / "Chasm Water Tiles" / "Chasm Water Tile 1.blend", args.theme_textures)
        if args.treasury:
            export_treasury(args.models.resolve(), out.with_name("treasury.dat"), args.theme_textures)
        if args.lair_and_pen:
            export_lair_and_pen(args.models.resolve(), out.with_name("lair-and-pen.dat"), args.theme_textures)
        magic = b"KNWMESH3"
    with tempfile.NamedTemporaryFile(dir=out.parent, delete=False) as stream:
        temp = Path(stream.name)
        stream.write(magic + profiles)
    temp.replace(out)
    print(f"Wrote {out}", flush=True)


if __name__ == "__main__":
    main()
