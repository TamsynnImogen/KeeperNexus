"""Export a rigged, animated creature .blend to a Keeper Nexus creature model.

Run in Blender background mode:
    blender -b RIGGED.blend --python-exit-code 1 --python tools/export_creature_model.py -- \
        --name imp --height 300 --faces 4000 --out GAME/fxdata/models

For high-poly presets, add --high-detail and optionally --garment OBJECT.
See docs/creature-models.md for cloth weights and LOD budgets.

The .blend needs one armature and one skinned mesh. Every Action is written
as a clip under its own name; the engine matches clip names to the creature's
sprite slots (Stand/Idle, Ambulate/Walk, Attack, GotHit/Hit, DropDead/Die,
Celebrate, ...). Writes <name>.knm and <name>.png (512 or 1024 px base colour).
"""

import argparse
import struct
import sys
from pathlib import Path

import bpy
from mathutils import Matrix

LOOPING = {"roar", "angry", "smoke", "piss", "eat", "dig", "prettydance", "scream", "torture", "torturedevice", "kinkydevice",
           "kinkylift", "unarmedwalk", "unarmedidle", "dying", "corpse", "hover", "sidehover", "hold", "holdgold", "tag", "cast", "grab", "powergrab", "idle", "stand", "walk", "ambulate", "run", "drag", "celebrate", "fly", "sleep", "relax"}


def arguments():
    parser = argparse.ArgumentParser()
    parser.add_argument("--name", required=True, help="creature code name, lower case (file name)")
    parser.add_argument("--height", type=float, required=True, help="rest height in map units (256 per subtile)")
    parser.add_argument("--faces", type=int, help="triangle budget (4000 legacy, 131072 high detail)")
    parser.add_argument("--high-detail", action="store_true", help="KNCRMD03, bake the current preset and export LODs")
    parser.add_argument("--lod-faces", default="12000,2500", help="medium and far triangle budgets")
    parser.add_argument("--garment", action="append", default=[], help="additional skinned clothing object (repeatable)")
    parser.add_argument("--out", required=True, type=Path)
    parser.add_argument("--texture-size", type=int, choices=(512, 1024))
    parser.add_argument("--clips", default="", help="comma separated Action names to export (default all)")
    parser.add_argument("--object", default="", help="export this mesh object (default: the armature's first mesh)")
    parser.add_argument("--ref", default="", help="mesh object whose height defines --height (default: the exported one)")
    parser.add_argument("--hue", type=float, default=0.0, help="rotate the base colour hue by this many degrees")
    parser.add_argument("--sat", type=float, default=1.0, help="scale saturation when --hue is given")
    parser.add_argument("--val", type=float, default=1.0, help="scale brightness when --hue is given")
    return parser.parse_args(sys.argv[sys.argv.index("--") + 1:])


def base_colour_image(mesh_object):
    for slot in mesh_object.material_slots:
        material = slot.material
        if material is None or not material.use_nodes:
            continue
        for node in material.node_tree.nodes:
            if node.type == "BSDF_PRINCIPLED":
                link = next(iter(node.inputs["Base Color"].links), None)
                if link and link.from_node.type == "TEX_IMAGE" and link.from_node.image:
                    return link.from_node.image
        for node in material.node_tree.nodes:
            if node.type == "TEX_IMAGE" and node.image:
                return node.image
    return None


def animation_data(args, rig, bones, to_map, from_map):
    wanted = [c for c in args.clips.split(",") if c] or [a.name for a in bpy.data.actions if a.users or a.use_fake_user]
    actions = [bpy.data.actions[name] for name in wanted if name in bpy.data.actions]
    if args.clips and len(actions) != len(wanted):
        raise ValueError("Requested animation is missing")
    if len(actions) > 32 or len({a.name.encode()[:15] for a in actions}) != len(actions):
        raise ValueError("Use at most 32 clips with unique 15-byte names")
    if not actions:
        if not args.high_detail:
            raise ValueError("No animation clips")
        # A model without actions can still be previewed in its authored pose.
        bpy.context.view_layer.update()
        pose = bytearray()
        for bone in bones:
            skin = to_map @ rig.pose.bones[bone.name].matrix @ bone.matrix_local.inverted() @ from_map
            pose += struct.pack("<12f", *(skin[r][c] for r in range(3) for c in range(4)))
        return 1, struct.pack("<16sHBB", b"Idle", 1, 30, 1), pose
    if rig.animation_data is None:
        rig.animation_data_create()
    for track in rig.animation_data.nla_tracks:
        track.mute = True
    clip_bytes = bytearray()
    pose_bytes = bytearray()
    inverse_bind = [bone.matrix_local.inverted() for bone in bones]
    scene = bpy.context.scene
    for action in actions:
        rig.animation_data.action = None
        # Channels absent from a clip must not inherit the preceding pose.
        for bone in rig.pose.bones:
            bone.matrix_basis = Matrix.Identity(4)
        rig.animation_data.action = action
        try:
            rig.animation_data.action_slot = action.slots[0]
        except (AttributeError, IndexError):
            pass
        first, last = (int(round(f)) for f in action.frame_range)
        looping = action.name.lower() in LOOPING
        frames = list(range(first, last if looping and last > first else last + 1))
        for frame in frames:
            scene.frame_set(frame)
            for i, bone in enumerate(bones):
                skin = to_map @ rig.pose.bones[bone.name].matrix @ inverse_bind[i] @ from_map
                pose_bytes += struct.pack("<12f", *(skin[r][c] for r in range(3) for c in range(4)))
        name = action.name.encode()[:15]
        clip_bytes += name.ljust(16, b"\0") + struct.pack("<HBB", len(frames), scene.render.fps, 1 if looping else 0)
        print(f"CLIP {action.name} frames {len(frames)} {'loop' if looping else 'once'}")

    return len(actions), clip_bytes, pose_bytes


def main():
    args = arguments()
    if args.texture_size is None:
        args.texture_size = 1024 if args.high_detail else 512
    args.out.mkdir(parents=True, exist_ok=True)
    rig = next(o for o in bpy.data.objects if o.type == "ARMATURE")
    body = (bpy.data.objects[args.object] if args.object
            else next(o for o in bpy.data.objects if o.type == "MESH" and o.find_armature() == rig))
    ref = bpy.data.objects[args.ref] if args.ref else body

    if len((args.name + ".png").encode()) > 31 or not 1 <= len(rig.data.bones) <= 256:
        raise ValueError("Model requires a short texture name and 1 to 256 bones")
    if args.high_detail:
        sys.path.insert(0, str(Path(__file__).resolve().parent))
        from export_creature_lods import export
        return export(args, rig, body, ref, animation_data)
    if args.garment:
        raise ValueError("--garment requires --high-detail")
    if args.faces is None:
        args.faces = 4000
    if not 1 <= args.faces <= 65535:
        raise ValueError("Use --high-detail for larger models")

    # Reduce to the triangle budget on a copy, keeping UVs and weights.
    work = body.copy()
    work.data = body.data.copy()
    bpy.context.scene.collection.objects.link(work)
    for modifier in list(work.modifiers):
        if modifier.type != "ARMATURE":
            work.modifiers.remove(modifier)
    armature_modifier = next((m for m in work.modifiers if m.type == "ARMATURE"), None)
    if armature_modifier:
        armature_modifier.show_viewport = False
    triangles = sum(len(p.vertices) - 2 for p in work.data.polygons)
    if triangles > args.faces:
        decimate = work.modifiers.new("decimate", "DECIMATE")
        decimate.ratio = args.faces / triangles
        decimate.use_collapse_triangulate = True
        bpy.context.view_layer.objects.active = work
        bpy.ops.object.modifier_move_to_index(modifier=decimate.name, index=0)
        bpy.ops.object.modifier_apply(modifier=decimate.name)
    # UV seams split vertices in KNM. Count them after simplification and
    # reduce again only for models that exceed the native vertex buffer.
    for attempt in range(5):
        mesh = work.data
        mesh.calc_loop_triangles()

        uv_layer = mesh.uv_layers.active.data
        vertex_key = {}
        vertices = []
        faces = []
        for triangle in mesh.loop_triangles:
            corners = []
            for loop in triangle.loops:
                vertex = mesh.loops[loop].vertex_index
                u, v = uv_layer[loop].uv
                key = (vertex, round(max(0.0, min(1.0, u)) * 65535), round(max(0.0, min(1.0, 1 - v)) * 65535))
                if key not in vertex_key:
                    vertex_key[key] = len(vertices)
                    vertices.append(key)
                corners.append(vertex_key[key])
            faces.append(corners)
        if len(vertices) <= 65535 and len(faces) <= args.faces:
            break
        ratio = min(65535 / len(vertices), args.faces / len(faces))
        decimate = work.modifiers.new("Seam budget", "DECIMATE")
        decimate.ratio = ratio * .94
        decimate.use_collapse_triangulate = True
        bpy.context.view_layer.objects.active = work
        bpy.ops.object.modifier_move_to_index(modifier=decimate.name, index=0)
        bpy.ops.object.modifier_apply(modifier=decimate.name)
    else:
        raise ValueError(f"Model too large: {len(vertices)} vertices, {len(faces)} faces")

    ref_mesh = mesh if ref is body else ref.data
    rest_z = min(v.co.z for v in ref_mesh.vertices)
    top_z = max(v.co.z for v in ref_mesh.vertices)
    scale = args.height / (top_z - rest_z)
    # Blender: character faces -Y with its left on +X. Map: north is -Y with
    # west on -X, so mirror X. Height is up in both.
    to_map = Matrix.Diagonal((-scale, scale, scale, 1.0)) @ Matrix.Translation((0, 0, -rest_z))
    from_map = to_map.inverted()

    bones = list(rig.data.bones)
    bone_index = {bone.name: i for i, bone in enumerate(bones)}
    group_bone = {g.index: bone_index.get(g.name) for g in work.vertex_groups}

    vertex_bytes = bytearray()
    skin_bytes = bytearray()
    for vertex, u, v in vertices:
        co = to_map @ mesh.vertices[vertex].co
        vertex_bytes += struct.pack("<hhhHH", *(max(-32768, min(32767, round(c))) for c in co), u, v)
        weights = sorted(((g.weight, group_bone.get(g.group)) for g in mesh.vertices[vertex].groups
                          if group_bone.get(g.group) is not None and g.weight > 0), reverse=True)[:4]
        total = sum(w for w, _ in weights) or 1.0
        quantised = [round(255 * w / total) for w, _ in weights]
        if quantised:
            quantised[0] += 255 - sum(quantised)
        padded = [(b, q) for (_, b), q in zip(weights, quantised)] + [(0, 0)] * (4 - len(weights))
        if not weights:
            padded[0] = (0, 255)
        skin_bytes += bytes(b for b, _ in padded) + bytes(q for _, q in padded)
    face_bytes = b"".join(struct.pack("<HHH", *face) for face in faces)

    count, clip_bytes, pose_bytes = animation_data(args, rig, bones, to_map, from_map)
    texture = f"{args.name}.png"
    header = b"KNCRMD01" + struct.pack("<HHHH", len(vertices), len(faces), len(bones), count)
    header += texture.encode().ljust(32, b"\0")
    (args.out / f"{args.name}.knm").write_bytes(header + vertex_bytes + skin_bytes + face_bytes + clip_bytes + pose_bytes)

    image = base_colour_image(body)
    if image is None:
        raise SystemExit("No base colour texture found on the mesh material")
    copy = image.copy()
    copy.scale(args.texture_size, args.texture_size)
    copy.filepath_raw = str(args.out / texture)
    copy.file_format = "PNG"
    copy.save()
    if args.hue:
        import colorsys
        import numpy as np
        px = np.array(copy.pixels[:]).reshape(-1, 4)
        hsv = np.array([colorsys.rgb_to_hsv(*c[:3]) for c in px])
        hsv[:, 0] = (hsv[:, 0] + args.hue / 360.0) % 1.0
        hsv[:, 1] *= args.sat
        hsv[:, 2] = np.clip(hsv[:, 2] * args.val, 0, 1)
        px[:, :3] = np.array([colorsys.hsv_to_rgb(*c) for c in hsv])
        copy.pixels[:] = px.ravel()
        copy.save()
        print(f"TINTED hue {args.hue:+.0f} degrees")
    print(f"EXPORTED {args.name}: {len(vertices)} vertices, {len(faces)} triangles, {len(bones)} bones, "
          f"{count} clips -> {args.out}")


main()
