"""Build a Keeper Nexus static lair pack from a creature reference directory.

blender -b -t 4 --factory-startup --disable-autoexec -noaudio --python-exit-code 1 \
    -P tools/export_creature_lairs.py -- REFERENCE_DIRECTORY FXDATA_DIRECTORY [--cache CACHE]

The roster's verified WFTO bed prefab mappings take priority over other meshes.
The source directory and its high-resolution models are left intact.
"""

import argparse
import csv
import ctypes
import hashlib
from functools import cache
from io import BytesIO
import json
import mmap
from pathlib import Path
import re
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory

import bpy
from mathutils import Vector
import numpy as np
from PIL import Image, ImageChops

sys.path.insert(0, str(Path(__file__).resolve().parent))
from convert_world_textures_ktx2 import convert
from export_wall_meshes import save_mesh


GROUPS = (
    "DungeonKeeper", "DungeonKeeper2", "KeeperFX", "Cultists",
    "SilentHill", "WarForTheOverworld", "DungeonKeeper2-Reimagined", "Hero-Lairs",
)
PREFERRED_SOURCES = {
    ("DungeonKeeper", "DRAGON"): "d5e7afd4-2263-4fc4-bed8-9441040f60f2.glb",
}
TEXTURE_SIZE = 512
FACE_LIMIT = 4096
VERTEX_LIMIT = 3 * FACE_LIMIT
FACE_TARGET = 2700
FOOTPRINT = 336
# Change the version when changing the compiled shape or texture format.
CACHE_VERSION = 3
LAMP = Vector((-.32, -.42, .85)).normalized()

# Mode, heading in quarter-turns, X and Y support bounds, and support height
# in unscaled prop units. Mode 1 identifies a mattress, mode 2 a perch.
REST_SURFACES = {
    "ARCHER": (1, 0, -64, 60, -106, 86, 88),
    "FAIRY": (1, 0, -88, 88, -71, 73, 177),
    "FLYING_TERROR": (2, 0, -55, -55, 21, 21, 146),
}


def source_meshes(reference):
    sources = {}
    for group in GROUPS:
        root = reference / group
        if not root.is_dir():
            continue
        for directory in sorted(root.iterdir(), key=lambda path: path.name.endswith("-Reimagined")):
            code = directory.name.removesuffix("-Reimagined")
            if not re.fullmatch(r"[A-Z][A-Z0-9_]*", code):
                continue
            preferred = PREFERRED_SOURCES.get((group, directory.name))
            files = sorted(directory.glob("*.glb"))
            if preferred and directory / preferred in files:
                files = [directory / preferred]
            if not files:
                files = sorted(directory.glob("*.blend"))
            if len(files) > 1:
                raise ValueError(f"Multiple lair sources in {directory}")
            if files:
                # Procedurally modelled hero beds have their foot at +Y.
                sources[code] = files[0], (-1 if files[0].stem.endswith("_bed") else 1)
    with (reference / "roster.csv").open(newline="") as roster:
        for row in csv.DictReader(roster):
            if row["reference_method"] == "Existing WFTO model":
                path = Path(row["source"])
                if not path.is_file():
                    raise FileNotFoundError(path)
                sources[row["code"]] = path, 1
    return sources


@cache
def cluster_function():
    source = Path(__file__).with_name("lair_mesh_clusters.c")
    with TemporaryDirectory(prefix="keeper-nexus-lair-clusters.") as temp:
        library = Path(temp) / "lair-mesh-clusters.so"
        subprocess.run(["cc", "-O2", "-shared", "-fPIC", str(source), "-o", str(library)], check=True)
        function = ctypes.CDLL(str(library)).lair_mesh_clusters
    array_pointer = np.ctypeslib.ndpointer(dtype=np.uint32, flags="C_CONTIGUOUS")
    function.argtypes = [array_pointer, ctypes.c_size_t, array_pointer, ctypes.c_size_t, array_pointer]
    function.restype = None
    return function


def connected_clusters(cells, triangles):
    cells = np.ascontiguousarray(cells, dtype=np.uint32)
    triangles = np.ascontiguousarray(triangles, dtype=np.uint32)
    parents = np.empty(len(cells), dtype=np.uint32)
    cluster_function()(cells, cells.size, triangles, triangles.size, parents)
    return parents


def cluster_dense_glb(path, grid_size):
    """Thin dense Tripo surfaces before applying Blender's collapse modifier.

    Collapse connected edges within each grid cell. Weld identical source
    positions for the geometry, but average the UVs without crossing seams.
    """
    with path.open("rb") as stream, mmap.mmap(stream.fileno(), 0, access=mmap.ACCESS_READ) as data:
        if data[:4] != b"glTF":
            return None
        json_size = struct.unpack_from("<I", data, 12)[0]
        asset = json.loads(data[20:20 + json_size])
        binary = 28 + json_size
        if len(asset.get("nodes", [])) != 1 or len(asset.get("meshes", [])) != 1:
            return None
        node = asset["nodes"][0]
        if any(key in node for key in ("matrix", "translation", "rotation", "scale")):
            return None
        primitives = asset["meshes"][0]["primitives"]
        if len(primitives) != 1:
            return None
        primitive = primitives[0]
        accessors = asset["accessors"]
        index = accessors[primitive["indices"]]
        if primitive.get("mode", 4) != 4 or index["count"] < 600000:
            return None
        material = asset["materials"][primitive["material"]]
        pbr = material["pbrMetallicRoughness"]
        if pbr.get("baseColorFactor", [1, 1, 1, 1]) != [1, 1, 1, 1]:
            return None

        def read_accessor(index, components):
            accessor = accessors[index]
            view = asset["bufferViews"][accessor["bufferView"]]
            kind = {5126: "<f4", 5125: "<u4", 5123: "<u2"}[accessor["componentType"]]
            item_size = np.dtype(kind).itemsize
            if view.get("byteStride", components * item_size) != components * item_size:
                raise ValueError(f"Unsupported interleaved mesh in {path}")
            start = binary + view.get("byteOffset", 0) + accessor.get("byteOffset", 0)
            # Own the arrays so the source mapping can close after clustering.
            return np.frombuffer(data, dtype=kind, count=accessor["count"] * components,
                                 offset=start).reshape(-1, components).copy()

        positions = read_accessor(primitive["attributes"]["POSITION"], 3)
        uvs = read_accessor(primitive["attributes"]["TEXCOORD_0"], 2)
        indices = read_accessor(primitive["indices"], 1).reshape(-1, 3)
        if len(positions) != len(uvs) or indices.max() >= len(positions):
            raise ValueError(f"Invalid geometry in {path}")

        welded, weld = np.unique(positions, axis=0, return_inverse=True)
        minimum = welded.min(axis=0)
        scale = (grid_size - 1) / max(welded.max(axis=0) - minimum)
        voxel = np.zeros(len(welded), dtype=np.uint32)
        for axis in range(3):
            voxel += np.rint((welded[:, axis] - minimum[axis]) * scale).astype(np.uint32) * grid_size**axis
        welded_faces = weld[indices]
        groups = connected_clusters(voxel, welded_faces)
        cells, remap = np.unique(groups, return_inverse=True)
        counts = np.bincount(groups)[cells]
        vertices = np.column_stack([np.bincount(groups, weights=welded[:, axis])[cells] / counts
                                    for axis in range(3)])
        vertices = vertices[:, (0, 2, 1)]
        vertices[:, 1] *= -1  # glTF +Y up to Blender +Z up

        triangles = remap[welded_faces]
        keep = (triangles[:, 0] != triangles[:, 1]) & (triangles[:, 1] != triangles[:, 2]) & (triangles[:, 0] != triangles[:, 2])
        triangles = triangles[keep]
        _, unique = np.unique(np.sort(triangles, axis=1), axis=0, return_index=True)
        uv_groups = connected_clusters(voxel[weld], indices)
        corners = uv_groups[indices[keep][unique]]
        counts = np.bincount(uv_groups)[corners]
        face_uv = np.stack([np.bincount(uv_groups, weights=uvs[:, dim])[corners] / counts
                            for dim in range(2)], axis=2)
        face_uv[:, :, 1] = 1 - face_uv[:, :, 1]
        image = asset["images"][asset["textures"][pbr["baseColorTexture"]["index"]]["source"]]
        view = asset["bufferViews"][image["bufferView"]]
        start = binary + view.get("byteOffset", 0)
        with Image.open(BytesIO(data[start:start + view["byteLength"]])) as texture:
            pixels = texture.convert("RGBA")
        if material.get("alphaMode", "OPAQUE") == "OPAQUE":
            pixels.putalpha(255)
        return vertices, triangles[unique], face_uv, pixels


def diffuse_image(material):
    if not material or not material.node_tree:
        raise ValueError("Lair mesh has no textured material")
    nodes = material.node_tree.nodes
    shader = next((node for node in nodes if node.type == "BSDF_PRINCIPLED"), None)
    diffuse = nodes.get("_Diffuse")
    if diffuse is None and shader:
        diffuse = next((link.from_node for link in shader.inputs["Base Color"].links
                        if link.from_node.type == "TEX_IMAGE"), None)
    if diffuse is None or diffuse.image is None or diffuse.image.packed_file is None:
        raise ValueError(f"No packed base colour in {material.name}")
    with Image.open(BytesIO(diffuse.image.packed_file.data)) as image:
        texture = image.convert("RGBA")
    if shader and (not shader.inputs["Alpha"].is_linked or material.get("Unity shader") == "EnvironmentMainAdditiveEM"):
        # The native additive mask is a lighting effect. The solid geometry
        # remains visible in the dungeon's depth-writing material pass.
        texture.putalpha(255)
    emission = nodes.get("_Emissive")
    if emission and emission.image and emission.image.packed_file:
        with Image.open(BytesIO(emission.image.packed_file.data)) as image:
            rgb = ImageChops.add(texture.convert("RGB"), image.convert("RGB").resize(texture.size))
        rgb.putalpha(texture.getchannel("A"))
        texture = rgb
    return texture


def load_source(path, grid_size):
    dense = cluster_dense_glb(path, grid_size) if path.suffix == ".glb" else None
    if dense is not None:
        bpy.ops.wm.read_factory_settings(use_empty=True)
        vertices, triangles, uvs, image = dense
        mesh = bpy.data.meshes.new("Lair surface")
        mesh.from_pydata(vertices, [], triangles)
        coordinates = mesh.uv_layers.new()
        coordinates.uv.foreach_set("vector", uvs.ravel())
        obj = bpy.data.objects.new("Lair", mesh)
        bpy.context.scene.collection.objects.link(obj)
        return [obj], {None: image}

    if path.suffix == ".blend":
        bpy.ops.wm.open_mainfile(filepath=str(path))
        bpy.context.scene.frame_set(1)
    else:
        bpy.ops.wm.read_factory_settings(use_empty=True)
        bpy.ops.import_scene.gltf(filepath=str(path))
    objects = [obj for obj in bpy.context.scene.objects
               if obj.type == "MESH" and not obj.hide_render and len(obj.data.polygons)]
    materials = dict.fromkeys(material for obj in objects for material in obj.data.materials)
    return objects, {material: diffuse_image(material) for material in materials}


def texture_atlas(materials):
    atlas = Image.new("RGBA", (TEXTURE_SIZE, TEXTURE_SIZE))
    grid = int(np.ceil(np.sqrt(len(materials))))
    cell = TEXTURE_SIZE // grid
    pad = 3
    inner = cell - 2 * pad
    tiles = {}
    for index, (material, source) in enumerate(materials.items()):
        x = (index % grid) * cell + pad
        y = (index // grid) * cell + pad
        image = source.resize((inner, inner), Image.Resampling.LANCZOS)
        atlas.paste(image, (x, y))
        atlas.paste(image.crop((0, 0, 1, inner)).resize((pad, inner)), (x - pad, y))
        atlas.paste(image.crop((inner - 1, 0, inner, inner)).resize((pad, inner)), (x + inner, y))
        for src, dst in ((y, y - pad), (y + inner - 1, y + inner)):
            atlas.paste(atlas.crop((x - pad, src, x + inner + pad, src + 1)).resize((cell, pad)), (x - pad, dst))
        tiles[material] = x, y, inner
    return atlas, tiles


class MeshLimitError(ValueError):
    pass


def export_mesh(source, forward, grid_size=111, target=FACE_TARGET):
    objects, materials = load_source(source, grid_size)
    if not objects or not materials:
        raise ValueError(f"No mesh or material in {source}")
    atlas, tiles = texture_atlas(materials)

    for obj in objects:
        obj.data.calc_loop_triangles()
    face_count = sum(len(obj.data.loop_triangles) for obj in objects)
    if face_count > target:
        for obj in objects:
            if len(obj.data.polygons) <= 8:
                continue
            modifier = obj.modifiers.new("Lair triangle budget", "DECIMATE")
            modifier.ratio = target / face_count
            modifier.use_collapse_triangulate = True
    bpy.context.view_layer.update()
    graph = bpy.context.evaluated_depsgraph_get()
    meshes = [(obj.matrix_world.copy(), obj.evaluated_get(graph).data) for obj in objects]
    bounds = [matrix @ vertex.co for matrix, mesh in meshes for vertex in mesh.vertices]
    lo, hi = [Vector([op(point[i] for point in bounds) for i in range(3)]) for op in (min, max)]
    centre = Vector(((lo.x + hi.x) / 2, (lo.y + hi.y) / 2, lo.z))
    span = hi - lo
    scale = FOOTPRINT / max(span.x, span.y, span.z * .8)
    vert_indices = {}
    faces = []
    for object_index, (matrix, mesh) in enumerate(meshes):
        mesh.calc_loop_triangles()
        uv = mesh.uv_layers.active
        if uv is None:
            raise ValueError(f"No UV map in {source}")
        uv = uv.data
        normals = matrix.to_3x3().inverted_safe().transposed()
        positions = [(matrix @ vertex.co - centre) * scale for vertex in mesh.vertices]
        for tri in mesh.loop_triangles:
            material = mesh.materials[tri.material_index].original if mesh.materials else None
            x, y, inner = tiles[material]
            corners = []
            for v, loop in zip(tri.vertices, tri.loops):
                u, t = uv[loop].uv
                t = 1 - t
                tex = tuple(round((offset + .5 + (inner - 1) * min(max(f, 0), 1)) * 65535 / TEXTURE_SIZE)
                            for offset, f in ((x, u), (y, t)))
                p = positions[v]
                # The north-facing room-prop axes are left-handed. Turn a
                # south-facing source through 180 degrees before reflecting Y.
                key = (round(-p.x * forward), round(p.y * forward), round(p.z), *tex)
                corners.append(vert_indices.setdefault(key, len(vert_indices)))
            if len(set(corners)) != 3:
                continue
            shade = round(255 * (.72 + .28 * max(0, (normals @ tri.normal).normalized().dot(LAMP))))
            faces.append(struct.pack("<HHHB", *corners, shade))
    if not 0 < len(vert_indices) <= VERTEX_LIMIT or not 0 < len(faces) <= FACE_LIMIT:
        raise MeshLimitError(f"{source} exceeds scenery bounds: {len(vert_indices)} vertices, {len(faces)} triangles")

    payload = struct.pack("<HHH", len(vert_indices), len(faces), 0)
    payload += b"".join(struct.pack("<hhhHH", *vertex) for vertex in vert_indices) + b"".join(faces)
    print(f"{source.name}: {len(vert_indices)} vertices, {len(faces)} triangles", flush=True)
    return payload, atlas


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("references", type=Path)
    parser.add_argument("fxdata", type=Path)
    parser.add_argument("--cache", type=Path)
    parser.add_argument("--asset", help="Compile only this creature's model into the cache")
    args = parser.parse_args(sys.argv[sys.argv.index("--") + 1:])
    sources = source_meshes(args.references)
    if args.asset:
        sources = {args.asset: sources[args.asset]}
    args.fxdata.mkdir(parents=True, exist_ok=True)
    if args.cache:
        args.cache.mkdir(parents=True, exist_ok=True)

    geometries, textures, metadata, failures = {}, [], [], []
    for code, (path, orientation) in sorted(sources.items()):
        # Keep the fitted bed and pillow height together. Re-clustering the
        # reference mesh loses the contact surface used by Rook's Sleep clip.
        if code == "ARCHER":
            path = Path(__file__).resolve().parents[1] / "art/lair/archer/Archer.bin"
            geometry = path.read_bytes()
            nv, nf, pad = struct.unpack_from("<3H", geometry)
            if pad or not 0 < nv <= VERTEX_LIMIT or not 0 < nf <= FACE_LIMIT or len(geometry) != 6 + nv*10 + nf*7:
                raise ValueError("Invalid fitted Archer bed")
            with Image.open(path.with_suffix(".png")) as image:
                if image.size != (TEXTURE_SIZE, TEXTURE_SIZE):
                    raise ValueError("Invalid Archer bed texture size")
                metadata.append((code, (geometry, len(textures)), path))
                textures.append(image.convert("RGBA"))
            continue
        with path.open("rb") as source:
            digest = hashlib.file_digest(source, "sha256").hexdigest()
        key = f"{CACHE_VERSION}-{orientation}-{digest}"
        if key not in geometries:
            blob_path = args.cache / f"{key}.bin" if args.cache else None
            image_path = args.cache / f"{key}.png" if args.cache else None
            if blob_path and blob_path.exists() and image_path.exists():
                geometry = blob_path.read_bytes()
                with Image.open(image_path) as image:
                    texture = image.convert("RGBA")
            else:
                try:
                    for grid, target in ((111, FACE_TARGET), (64, 2200), (44, 1800), (32, 1500), (24, 1000)):
                        try:
                            geometry, texture = export_mesh(path, orientation, grid, target)
                            break
                        except MeshLimitError:
                            if grid == 24:
                                raise
                except Exception as e:
                    failures.append(code)
                    print(f"Could not export {code} from {path}: {e}", file=sys.stderr, flush=True)
                    continue
                if blob_path:
                    save_mesh(blob_path, geometry)
                    texture.save(image_path)
            geometries[key] = geometry, len(textures)
            textures.append(texture)
        asset = geometries[key]
        metadata.append((code, asset, path))
    if failures:
        raise RuntimeError(f"Lair export failed for {', '.join(failures)}")
    if args.asset:
        return
    if not 2 <= len(textures) <= 128 or any(len(code) >= 32 for code, _, _ in metadata):
        raise ValueError("Lair pack exceeds runtime texture or name limits")

    payload = bytearray(b"KNLAIRS2" + struct.pack("<H", len(metadata)))
    for _, (geometry, _), _ in metadata:
        payload.extend(geometry)
    for code, (_, layer), source in metadata:
        rest = REST_SURFACES.get(code, (0, 0, 0, 0, 0, 0, 0))
        # The four-poster has a raised headboard and an asymmetric pillow.
        # Keep automatic fitting for packs that still use the original lair.
        if code == "DARK_MISTRESS" and source.name == "Dark Mistress Lair Bed.glb":
            rest = (1, 0, -72, 56, -82, 104, 102)
        payload.extend(struct.pack("<32sHBB5h", code.encode("ascii"), layer + 1, *rest))

    atlas = Image.new("RGBA", (TEXTURE_SIZE, TEXTURE_SIZE * len(textures)))
    for layer, texture in enumerate(textures):
        atlas.paste(texture, (0, TEXTURE_SIZE * layer))
    atlas_path = args.fxdata / "creature-lairs.png"
    atlas.save(atlas_path)
    convert(atlas_path, terrain=True)
    save_mesh(args.fxdata / "creature-lairs.dat", payload)
    print(f"Exported {len(metadata)} creature mappings with {len(textures)} distinct materials", flush=True)
    for code, (_, layer), path in metadata:
        print(f"{code}: material {layer + 1}, {path}", flush=True)


if __name__ == "__main__":
    main()
