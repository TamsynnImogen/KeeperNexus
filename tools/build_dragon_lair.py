"""Model the Dragon's obsidian nest from the Keeper Nexus lair concept.

Run with Blender: blender -b -t 2 -P tools/build_dragon_lair.py -- REFERENCE_DIRECTORY
"""

import math
from pathlib import Path
import random
import sys

import bpy
import numpy as np
from mathutils import Vector


def stone_material():
    image = bpy.data.images.new("Obsidian and amethyst", width=512, height=512, alpha=False)
    rng = np.random.default_rng(339)
    texture = np.zeros((512, 512), dtype=np.float32)
    for size, amplitude in ((4, .17), (16, .09), (64, .065), (128, .025), (512, .025)):
        octaves = rng.random((size, size))
        grid = np.arange(512) * size / 512
        base = grid.astype(int)
        next_cell = (base + 1) % size
        blend = grid - base
        blend = blend * blend * (3 - 2 * blend)
        rows = octaves[base, :] * (1 - blend[:, None]) + octaves[next_cell, :] * blend[:, None]
        texture += amplitude * (rows[:, base] * (1 - blend) + rows[:, next_cell] * blend - .5)
    dark = texture[:, :256, None] + np.array([.28, .255, .30])
    violet = texture[:, 256:, None] * 1.35 + np.array([.48, .28, .55])
    pixels = np.ones((512, 512, 4), dtype=np.float32)
    pixels[:, :, :3] = np.clip(np.concatenate((dark, violet), axis=1), 0, 1)
    image.pixels.foreach_set(pixels.ravel())
    image.pack()

    material = bpy.data.materials.new("Obsidian and amethyst")
    material.use_nodes = True
    nodes = material.node_tree.nodes
    albedo = nodes.new("ShaderNodeTexImage")
    albedo.image = image
    shader = nodes.get("Principled BSDF")
    shader.inputs["Roughness"].default_value = .84
    material.node_tree.links.new(albedo.outputs["Color"], shader.inputs["Base Color"])
    return material


def solid(name, points, faces, material, crystal_faces=()):
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(points, [], faces)
    mesh.update()
    uv = mesh.uv_layers.new()
    for polygon in mesh.polygons:
        axis = max(range(3), key=lambda i: abs(polygon.normal[i]))
        u, v = ((1, 2), (0, 2), (0, 1))[axis]
        tile = .5 if polygon.index in crystal_faces else 0
        for loop in polygon.loop_indices:
            co = mesh.vertices[mesh.loops[loop].vertex_index].co
            uv.data[loop].uv = tile + .023 + .454 * (co[u] + 1.3) / 2.6, .05 + .9 * (co[v] + 1.3) / 2.6
    mesh.materials.append(material)
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    return obj


def layered_ring(name, rings, material, crystal_faces=()):
    steps = len(rings[0])
    points = [point for ring in rings for point in ring]
    faces = [tuple(reversed(range(steps)))]
    for row in range(len(rings) - 1):
        for j in range(steps):
            a, b = row * steps + j, row * steps + (j + 1) % steps
            faces.append((a, b, b + steps, a + steps))
    faces.append(tuple(range(len(points) - steps, len(points))))
    return solid(name, points, faces, material, crystal_faces)


def rock(name, x, y, sx, sy, height, angle, material, rng, crystal):
    rings = []
    noise = [rng.uniform(.85, 1.1) for _ in range(6)]
    lean = rng.uniform(-.22, .23)
    for z, factor in ((0, .85), (.22, 1), (.80, .74), (1, .49)):
        ring = []
        for j in range(6):
            a = j * math.tau / 6
            dx = math.cos(a) * sx * factor * noise[j] + lean * sx * z
            dy = math.sin(a) * sy * factor * noise[j]
            ring.append((x + dx * math.cos(angle) - dy * math.sin(angle),
                         y + dx * math.sin(angle) + dy * math.cos(angle),
                         height * z * (noise[j] if z > .3 else 1)))
        rings.append(ring)
    layered_ring(name, rings, material, (8, 9, 14) if crystal else ())


def curl(material):
    # A crescent of basalt rising from the back, arcing over the head of the nest.
    path = [(-.64, .08, .39, .29), (-.76, .35, .37, .22), (-.84, .62, .29, .18),
            (-.77, .85, .25, .15), (-.55, 1.00, .20, .12), (-.31, .98, .145, .092),
            (-.18, .86, .095, .066), (-.20, .74, .04, .036), (-.26, .73, .013, .014)]
    rings = []
    for i, (y, z, width, depth) in enumerate(path):
        prev, next_point = path[max(i - 1, 0)], path[min(i + 1, len(path) - 1)]
        ty, tz = Vector((next_point[0] - prev[0], next_point[1] - prev[1])).normalized()
        x = .08 * math.sin(i * math.pi / len(path))
        rings.append([(x + width * math.cos(a), y - tz * depth * math.sin(a), z + ty * depth * math.sin(a))
                      for a in (j * math.tau / 8 for j in range(8))])
    obj = layered_ring("Crescent headrest", rings, material, (15, 23, 31, 34, 42))
    # The swept rings wind about the path in reverse order compared with the rock rings.
    obj.data.flip_normals()


def main():
    output = Path(sys.argv[sys.argv.index("--") + 1])
    output.mkdir(parents=True, exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    material = stone_material()
    rng = random.Random(113)
    angles = [i * math.tau / 24 for i in range(24)]
    layered_ring("Basalt sleeping platform", [
        [(math.cos(a) * radius, math.sin(a) * radius * .91, z) for a in angles]
        for radius, z in ((.94, 0), (.94, .083), (.85, .155), (.82, .167))
    ], material)
    # Low entry and seven irregular perimeter boulders leave a wide sleeping platform.
    rock("Entry step", 0, .81, .43, .30, .13, .13, material, rng, False)
    for i, (angle, height) in enumerate(((.79, .27), (.32, .40), (-.24, .44), (-.65, .39),
                                         (-1.03, .33), (-2.00, .36), (-2.53, .43),
                                         (-3.05, .39), (-3.72, .27))):
        rock(f"Rim boulder {i + 1}", .86 * math.cos(angle), .82 * math.sin(angle), .27, .24,
             height, angle, material, rng, i in (1, 3, 5, 7))
    curl(material)
    bpy.ops.wm.save_as_mainfile(filepath=str(output / "DRAGON_bed.blend"))
    bpy.ops.export_scene.gltf(filepath=str(output / "DRAGON_bed.glb"), export_format="GLB")


if __name__ == "__main__":
    main()
