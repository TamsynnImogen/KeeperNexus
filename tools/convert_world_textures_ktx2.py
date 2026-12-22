#!/usr/bin/env python3
"""Write lossless RGBA8 KTX2 companions for Keeper Nexus world textures."""

import argparse
import os
from pathlib import Path
import struct
from tempfile import NamedTemporaryFile

from PIL import Image


TILE_SIZE = 512
TERRAIN_ATLASES = (
    "wall-albedo.png",
    "bridge-materials.png",
    "nexus-room-materials.png",
    "nexus-room-surfaces.png",
    "nexus-casino.png",
)
KTX2_IDENTIFIER = b"\xabKTX 20\xbb\r\n\x1a\n"
VK_FORMAT_R8G8B8A8_UNORM = 37


def rgba8_descriptor():
    # Khronos RGBSDA basic descriptor, BT.709 primaries, linear transfer and straight alpha.
    samples = b"".join(
        struct.pack("<HBB4BII", offset, 7, channel, 0, 0, 0, 0, 0, 255)
        for offset, channel in ((0, 0), (8, 1), (16, 2), (24, 15))
    )
    block_size = 24 + len(samples)
    return struct.pack("<IIHH4B4B8B", 4 + block_size, 0, 2, block_size,
                       1, 1, 1, 0, 0, 0, 0, 0, 4, 0, 0, 0, 0, 0, 0, 0) + samples


def convert(source, *, terrain):
    target = source.with_suffix(".ktx2")
    descriptor = rgba8_descriptor()
    with Image.open(source) as image:
        width, height = image.size
        if (terrain and (width != TILE_SIZE or height == 0 or height % TILE_SIZE)) or (not terrain and (width != height or width not in (512, 1024))):
            raise ValueError(f"Unsupported texture size {width}x{height} in {source}")
        layers = height // TILE_SIZE if terrain else 0
        pixel_bytes = width * height * 4

        # A zero level count stores only mip 0 and asks the loader to generate the mip chain.
        # Terrain strips are represented as genuine 512x512 array layers in the same order.
        header_format = "<12s13I2Q"
        descriptor_offset = struct.calcsize(header_format) + struct.calcsize("<3Q")
        pixel_offset = (descriptor_offset + len(descriptor) + 3) & ~3
        header = struct.pack(header_format, KTX2_IDENTIFIER, VK_FORMAT_R8G8B8A8_UNORM,
                             1, width, width, 0, layers, 1, 0, 0,
                             descriptor_offset, len(descriptor), 0, 0, 0, 0)
        level = struct.pack("<3Q", pixel_offset, pixel_bytes, pixel_bytes)

        with NamedTemporaryFile(dir=target.parent, prefix=f".{target.name}.", delete=False) as output:
            temporary = Path(output.name)
            try:
                output.write(header)
                output.write(level)
                output.write(descriptor)
                output.write(bytes(pixel_offset - output.tell()))
                for y in range(0, height, width):
                    output.write(image.crop((0, y, width, y + width)).convert("RGBA").tobytes())
                output.close()
                temporary.chmod(0o644)
                os.replace(temporary, target)
            finally:
                temporary.unlink(missing_ok=True)
    return target.stat().st_size


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path, help="a Keeper Nexus runtime or the repository's config directory")
    root = parser.parse_args().directory
    if not (root / "fxdata").is_dir():
        parser.error(f"{root} has no fxdata directory")
    terrain = [root / "fxdata" / name for name in TERRAIN_ATLASES]
    terrain = [path for path in terrain if path.is_file()]
    models = sorted([*(root / "fxdata/models").glob("*.png"), *root.glob("mods/*/fxdata/models/*.png")])
    if not terrain and not models:
        parser.error(f"{root} contains no world texture PNGs")
    total_bytes = sum(convert(path, terrain=True) for path in terrain)
    total_bytes += sum(convert(path, terrain=False) for path in models)
    print(f"{root}: {len(terrain)} terrain arrays and {len(models)} model textures, "
          f"{total_bytes / (1024 * 1024):.1f} MiB of lossless RGBA8 KTX2")


if __name__ == "__main__":
    main()
