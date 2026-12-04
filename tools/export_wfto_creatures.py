"""Convert supplied Blender vertex-animation assets into Nexus models and sprites.

Run `blender -b --python-exit-code 1 --python tools/export_wfto_creatures.py --
--source /path/to/models --out out/wfto-export`. The original files are read only.
"""

import argparse
import json
import math
from pathlib import Path
import struct
import sys
import zipfile
import zlib

import bpy
import numpy as np


MANIFEST = Path(__file__).with_name("wfto_creatures.json")
MAX_VERTICES = 8192
MAX_TRIANGLES = 8192
ATLAS_SIZE = 512


def code_for(entry):
    return "wfto_" + entry["name"].lower().replace(" ", "_")


def rgba_png(pixels):
    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data))
    height, width = pixels.shape[:2]
    scanlines = b"".join(b"\0" + row.tobytes() for row in pixels)
    return (b"\x89PNG\r\n\x1a\n"
            + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(scanlines, 5)) + chunk(b"IEND", b""))


def colour_image(material):
    if material is None or not material.use_nodes:
        return None
    images = [node for node in material.node_tree.nodes if node.type == "TEX_IMAGE" and node.image]
    for hint in ("diffuse", "maintex", "base color", "albedo"):
        for node in images:
            if hint in node.name.lower():
                return node.image
    return None


def make_atlas(meshes):
    images = list(dict.fromkeys(colour_image(slot.material) for obj in meshes for slot in obj.material_slots))
    if not images:
        images = [None]
    tiles = math.ceil(math.sqrt(len(images)))
    size = ATLAS_SIZE // tiles
    atlas = np.full((ATLAS_SIZE, ATLAS_SIZE, 4), 255, dtype=np.uint8)
    offsets = {}
    for index, source in enumerate(images):
        y, x = (index // tiles) * size, (index % tiles) * size
        offsets[source] = (x + 1, y + 1, size - 3)
        if source is None:
            atlas[y:y + size, x:x + size, :3] = (145, 127, 110)
            continue
        image = source.copy()
        image.scale(size, size)
        raw = np.empty(size * size * 4, dtype=np.float32)
        image.pixels.foreach_get(raw)
        atlas[y:y + size, x:x + size, :3] = np.rint(np.clip(raw.reshape(size, size, 4)[::-1, :, :3], 0, 1) * 255)
        bpy.data.images.remove(image)
    return atlas, offsets


def mesh_topology(meshes, offsets):
    vertices, uvs, faces = [], [], []
    for obj in meshes:
        mesh = obj.data
        mesh.calc_loop_triangles()
        uv_layer = mesh.uv_layers.active
        if uv_layer is None:
            raise ValueError(f"{obj.name} has no UV map")
        source_vertices, mapped = [], {}
        for tri in mesh.loop_triangles:
            material = mesh.materials[tri.material_index] if mesh.materials else None
            x, y, size = offsets[colour_image(material)]
            corners = []
            for loop in tri.loops:
                vertex = mesh.loops[loop].vertex_index
                u, v = uv_layer.data[loop].uv
                u = round((x + min(max(u, 0), 1) * size) * 65535 / ATLAS_SIZE)
                v = round((y + min(max(1 - v, 0), 1) * size) * 65535 / ATLAS_SIZE)
                key = (vertex, u, v)
                if key not in mapped:
                    mapped[key] = len(uvs)
                    source_vertices.append(vertex)
                    uvs.append((u, v))
                corners.append(mapped[key])
            faces.append(corners)
        vertices.append(np.array(source_vertices))
    if len(uvs) > MAX_VERTICES or len(faces) > MAX_TRIANGLES:
        raise ValueError(f"model exceeds engine limit: {len(uvs)} vertices, {len(faces)} triangles")
    return vertices, np.array(uvs, dtype="<u2"), np.array(faces, dtype="<u2")


def sample_vertices(meshes, vertices, frame):
    whole = int(frame)
    scene = bpy.context.scene
    scene.frame_set(whole, subframe=frame - whole)
    depsgraph = bpy.context.evaluated_depsgraph_get()
    parts = []
    for obj, ids in zip(meshes, vertices):
        evaluated = obj.evaluated_get(depsgraph)
        mesh = evaluated.to_mesh()
        coords = np.empty(len(mesh.vertices) * 3, np.float32)
        mesh.vertices.foreach_get("co", coords)
        evaluated.to_mesh_clear()
        matrix = np.array(obj.matrix_world)
        parts.append(coords.reshape(-1, 3)[ids] @ matrix[:3, :3].T + matrix[:3, 3])
    return np.vstack(parts)


def tilt(points, angle, pivot=0):
    output = points.copy()
    cosine, sine = math.cos(angle), math.sin(angle)
    height = points[:, 2] - pivot
    output[:, 1] = points[:, 1] * cosine - height * sine
    output[:, 2] = points[:, 1] * sine + height * cosine + pivot
    return output


def roll(points, angle, pivot=0):
    output = points.copy()
    cosine, sine = math.cos(angle), math.sin(angle)
    height = points[:, 2] - pivot
    output[:, 0] = points[:, 0] * cosine - height * sine
    output[:, 2] = points[:, 0] * sine + height * cosine + pivot
    return output


def grab_clip(idle, height, motion):
    """Held by the hand at the top of the body: swing from the grip and struggle."""
    ground = idle[0]
    x, y, z = ground.T
    relative_z = z / height
    side = np.where(x < 0, -1, 1)
    reach = max(np.max(np.abs(x)), 1)
    lower = np.clip((0.55 - relative_z) * 2.4, 0, 1)
    arms = np.clip((np.abs(x) / reach - 0.45) * 2.5, 0, 1) * np.clip(1 - np.abs(relative_z - 0.62) * 4, 0, 1)
    top = np.max(z)
    poses = []
    for index in range(16):
        turn = 2 * np.pi * index / 16
        pose = idle[index % len(idle)].copy()
        kick = math.sin(2 * turn)
        if motion in ("walk", "heavy", "beast"):
            # Legs hang lower and kick in turn; arms flail.
            pose[:, 2] -= lower * height * 0.05
            pose[:, 1] += kick * side * lower * height * (0.08 if motion == "heavy" else 0.12)
            pose[:, 2] += np.maximum(0, kick * side) * lower * height * 0.04
            pose[:, 2] += math.sin(2 * turn + 1.2) * side * arms * height * 0.07
        elif motion == "fly":
            # Panicked wing beats at twice the flying rate.
            wings = np.clip(np.abs(x) / reach, 0, 1)
            pose[:, 2] += math.sin(4 * turn) * wings * wings * height * 0.24
        else:
            # Floating bodies trail and ripple beneath the grip.
            pose[:, 1] += math.sin(2 * turn - relative_z.mean()) * lower * height * 0.08
            pose[:, 0] += math.sin(2 * turn + 0.8) * lower * height * 0.05
        # The whole body swings like a pendulum from the grip.
        pose = tilt(pose, 0.16 * math.sin(turn), top)
        pose = roll(pose, 0.09 * math.sin(turn + 1.1), top)
        poses.append(pose)
    return poses


def clips_for(idle, height, motion):
    ground = idle[0]
    x, y, z = ground.T
    phase = np.sin(2 * np.pi * np.arange(8) / 8)
    relative_z = z / height
    walk = []
    for index, wave in enumerate(phase):
        pos = idle[index % len(idle)].copy()
        if motion in ("walk", "heavy", "beast"):
            lower = np.clip((0.51 - relative_z) * 2.8, 0, 1)
            gait = np.where(x < 0, -1, 1)
            if motion == "beast":
                gait = gait * np.where(y < 0, -1, 1)
            stride = wave * gait
            pos[:, 1] += stride * height * (0.09 if motion == "heavy" else 0.14) * lower
            pos[:, 2] += np.maximum(0, stride) * height * 0.075 * lower
            pos[:, 2] += (wave * wave) * height * 0.035
        elif motion == "fly":
            wings = np.clip(np.abs(x) / max(np.max(np.abs(x)), 1), 0, 1)
            pos[:, 2] += wave * wings * wings * height * 0.21 + height * 0.11
        else:
            pos[:, 2] += wave * height * 0.06 + height * 0.09
        walk.append(pos)
    attack = []
    for amount in (0, -0.22, 0.65, 1, 0.42, 0):
        pose = tilt(ground, 0.35 * amount, height * 0.30)
        pose[:, 1] -= height * amount * 0.16 * np.clip(relative_z * 1.5, 0, 1)
        attack.append(pose)
    die = []
    for amount in (0, 0.15, 0.35, 0.60, 0.85, 1):
        pose = tilt(ground, -1.41 * amount)
        pose[:, 2] -= min(pose[:, 2].min(), 0)
        die.append(pose)
    return {
        "Stand": (idle, 10, True),
        "Walk": (walk, 13, True),
        "Attack": (attack, 14, False),
        "Hit": ([ground, tilt(ground, -0.24), ground], 14, False),
        "Dying": ([die[3], die[4], die[3]], 5, True),
        "Die": (die, 16, False),
        "Corpse": ([die[-1]], 1, False),
        "Sleep": ([die[-1]], 1, True),
        "Celebrate": ([tilt(ground, a) for a in (0, -0.14, 0, 0.14)], 8, True),
        "Grab": (grab_clip(idle, height, motion), 12, True),
    }


def save_model(out, name, uvs, faces, clips):
    vertices = np.c_[np.asarray(clips["Stand"][0][0]).round().astype("<i2").view("<u2"), uvs]
    descriptions = b""
    frames = []
    for label, (sequence, fps, looping) in clips.items():
        descriptions += struct.pack("<16sHBB", label.encode(), len(sequence), fps, looping)
        frames.append(np.rint(sequence).astype("<i2").tobytes())
    header = struct.pack("<8sHHHH32s", b"KNCRMD02", len(uvs), len(faces), 0, len(clips), (name + ".png").encode())
    (out / (name + ".knm")).write_bytes(header + vertices.tobytes() + faces.tobytes() + descriptions + b"".join(frames))


def sprite(points, triangles, uv, atlas, angle, height, overhead, size):
    x, y, z = points.T
    across, depth = x * math.cos(angle) - y * math.sin(angle), x * math.sin(angle) + y * math.cos(angle)
    elevation = 0.58 if overhead else 0.12
    scale = size * 0.73 / max(height, np.max(np.abs(across)) * 2)
    screen = np.column_stack((size / 2 + across * scale, size * 0.84 - (z + depth * elevation) * scale))
    depth = depth - z * elevation
    canvas = np.zeros((size, size, 4), dtype=np.uint8)
    zbuffer = np.full((size, size), np.inf, dtype=np.float32)
    for face in triangles:
        (ax, ay), (bx, by), (cx, cy) = screen[face]
        x0, x1 = max(0, math.floor(min(ax, bx, cx))), min(size, math.ceil(max(ax, bx, cx)))
        y0, y1 = max(0, math.floor(min(ay, by, cy))), min(size, math.ceil(max(ay, by, cy)))
        denominator = (by - cy) * (ax - cx) + (cx - bx) * (ay - cy)
        if denominator == 0 or x0 >= x1 or y0 >= y1:
            continue
        yy, xx = np.ogrid[y0:y1, x0:x1]
        a = ((by - cy) * (xx + 0.5 - cx) + (cx - bx) * (yy + 0.5 - cy)) / denominator
        b = ((cy - ay) * (xx + 0.5 - cx) + (ax - cx) * (yy + 0.5 - cy)) / denominator
        c = 1 - a - b
        distance = a * depth[face[0]] + b * depth[face[1]] + c * depth[face[2]]
        current = zbuffer[y0:y1, x0:x1]
        take = (a >= 0) & (b >= 0) & (c >= 0) & (distance < current)
        if not take.any():
            continue
        current[take] = distance[take]
        source = a[take, None] * uv[face[0]] + b[take, None] * uv[face[1]] + c[take, None] * uv[face[2]]
        u, v = np.clip(np.rint(source * (ATLAS_SIZE - 1) / 65535).astype(int), 0, ATLAS_SIZE - 1).T
        canvas[y0:y1, x0:x1][take] = atlas[v, u]
    return canvas


def pack_sprites(out, name, uvs, faces, atlas, clips, height):
    # Five source directions cover the eight rotation bands with the engine's mirroring.
    icons, definitions = [], []
    with zipfile.ZipFile(out / (name + ".zip"), "w", zipfile.ZIP_DEFLATED) as archive:
        for label, size in (("PORTRAIT", 64), ("ICON", 32), ("LAIR_SPRITE", 48)):
            file = label.lower() + ".png"
            archive.writestr(file, rgba_png(sprite(clips["Stand"][0][0], faces, uvs, atlas, 0.27, height, False, size)))
            icons.append({"name": name.upper() + "_" + label, "file": [file]})
        for label, clip_name, frames, size in (("STAND", "Stand", 1, 64), ("WALK", "Walk", 4, 64),
                                                 ("ATTACK", "Attack", 3, 64), ("HIT", "Hit", 2, 64), ("GRAB", "Grab", 4, 64),
                                                 ("FALL", "Die", 3, 72), ("CORPSE", "Corpse", 1, 72)):
            poses = clips[clip_name][0]
            sides = {}
            for view in ("td", "fp"):
                groups = []
                for direction in range(5):
                    group = []
                    for i in range(frames):
                        frame = poses[min(len(poses) - 1, i * len(poses) // frames)]
                        path = f"{label}/{view}-{direction}-{i}.png"
                        pixels = sprite(frame, faces, uvs, atlas, direction * math.pi / 4, height,
                                        view == "td", size)
                        archive.writestr(path, rgba_png(pixels))
                        group.append({"file": path})
                    groups.append(group)
                sides[view] = groups
            definitions.append({"name": name.upper() + "_" + label, "rotatable": True,
                                "fp_offset_x": size // 2, "fp_offset_y": round(size * 0.84),
                                "td_offset_x": size // 2, "td_offset_y": round(size * 0.84), **sides})
        archive.writestr("icons.json", json.dumps(icons))
        archive.writestr("sprites.json", json.dumps(definitions))


def export(entry, path, out, with_sprites):
    bpy.ops.wm.open_mainfile(filepath=str(path))
    ignore = entry.get("ignore", [])
    objects = [o for o in bpy.context.scene.objects if o.type == "MESH" and not o.hide_render and o.name not in ignore]
    atlas, offsets = make_atlas(objects)
    vertices, uvs, faces = mesh_topology(objects, offsets)
    action = next((a for a in bpy.data.actions if a.name.lower().startswith("idle")), None)
    if action is None:
        action = next(iter(bpy.data.actions), None)
    first, last = action.frame_range if action is not None else (1.0, 1.0)
    points = [sample_vertices(objects, vertices, first + i * (last - first) / 12) for i in range(12)]
    ground = np.min(points[0][:, 2])
    size = entry["height"] / (np.max(points[0][:, 2]) - ground)
    centre = (points[0].min(axis=0) + points[0].max(axis=0)) * 0.5
    centre[2] = ground
    yaw = math.radians(entry.get("yaw", 0))
    rotation = np.array([[math.cos(yaw), -math.sin(yaw), 0], [math.sin(yaw), math.cos(yaw), 0], [0, 0, 1]])
    idle = [((p - centre) @ rotation.T) * np.array([-size, size, size]) for p in points]
    clips = clips_for(idle, entry["height"], entry["motion"])
    name = code_for(entry)
    save_model(out, name, uvs, faces, clips)
    (out / (name + ".png")).write_bytes(rgba_png(atlas))
    if with_sprites:
        pack_sprites(out, name, uvs, faces, atlas, clips, entry["height"])
    print(f"EXPORTED {name}: {len(uvs)} vertices and {len(faces)} triangles", flush=True)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--source", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--only", nargs="*")
    parser.add_argument("--models-only", action="store_true")
    args = parser.parse_args(sys.argv[sys.argv.index("--") + 1:])
    args.out = args.out.resolve()
    args.out.mkdir(parents=True, exist_ok=True)
    entries = json.loads(MANIFEST.read_text())
    for entry in entries:
        name = code_for(entry)
        if args.only and name not in args.only:
            continue
        source = entry.get("source", entry["name"])
        paths = list(args.source.glob(f"*/{source}.blend"))
        if len(paths) != 1:
            raise ValueError(f"Expected exactly one {source}.blend under {args.source}")
        export(entry, paths[0], args.out, not args.models_only)


if __name__ == "__main__":
    main()
