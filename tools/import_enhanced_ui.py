#!/usr/bin/env python3
"""Build the optional Nexus UI archive from a local KeeperFX Enhanced install."""

import argparse
from io import BytesIO
import shutil
import struct
import subprocess
import tempfile
import zipfile
import zlib
from collections import Counter
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw


SCALE = 4
SHEETS = {
    ("ldata", "ldata/front.pal"): ("frontbit", "frontft1", "frontft2", "frontft3", "frontft4"),
    ("ldata", "ldata/torture.pal"): ("fronttor", *(f"door{i:02}" for i in range(1, 10))),
    ("ldata", "campgns/keeporig_lnd/rgmap00.pal"):
        ("dkflag00", "lndflag_ens", "lndflag_pin", "netflag", "netflag_ens", "netflag_pin", "netfont"),
    ("campgns/keeporig_lnd", "campgns/keeporig_lnd/rgmap00.pal"): ("maphand",),
    ("data", "data/palette.dat"): (
        "pointer64", "gui1-32", "gui1-64", "gui2-32", "gui2-64", "font1-32", "font1-64",
        "font2-32", "font2-64", "gmapbug", "points64", *(f"swipe{i:02}" for i in range(1, 8)),
    ),
}
SCREENS = (
    ("data/gmap64.raw", "data/palette.dat", "gmap64.raw.png"),
    ("data/gmap32.raw", "data/palette.dat", "gmap64.raw.png"),
    ("data/loading64.raw", "data/loading64.pal", "loading64.raw.png"),
    ("data/loading32.raw", "data/loading32.pal", "loading64.raw.png"),
    ("data/startfx64.raw", "data/startfx64.pal", "startfx64.raw.png"),
    ("data/startfx32.raw", "data/startfx32.pal", "startfx64.raw.png"),
    ("data/legal64.raw", "data/legal64.pal", "legal64.raw.png"),
    ("data/legal32.raw", "data/legal32.pal", "legal64.raw.png"),
    ("data/legal-720p-wide.raw", "data/legal-720p-wide.pal", "legal-720p-wide.raw.png"),
    ("data/legal-1080p-wide.raw", "data/legal-1080p-wide.pal", "legal-720p-wide.raw.png"),
    ("ldata/torture.raw", "ldata/torture.pal", "torture.raw.png"),
    ("data/nocd.raw", "data/nocd.pal", None),
    *((f"campgns/keeporig_lnd/rgmap{i:02}.raw", f"campgns/keeporig_lnd/rgmap{i:02}.pal",
       f"keeporig_lnd/rgmap{i:02}.raw.png") for i in range(22)),
)
MOVIES = ("bullfrog.smk", "ea.smk", "intromix.smk", "drag.smk", "outromix.smk")

# Five animation frames, with a left cap, repeating middle and right cap for each.
FRONT_BUTTON_FRAMES = range(2, 17, 3)
# The Enhanced upscale breaks up the repeating panel textures with hard-edged blocks.
FRONT_PANELS = set(range(25, 78)) | {79, 80, 81, 82}
FRONT_STONE = Path(__file__).resolve().parent.parent / "res/menu-frame-stone.png"
LANDVIEW_SHEETS = {"dkflag00.dat", "lndflag_ens.dat", "lndflag_pin.dat",
                   "netflag.dat", "netflag_ens.dat", "netflag_pin.dat", "netfont.dat", "maphand.dat"}


def read_legacy(path, decoder):
    data = path.read_bytes()
    if data.startswith(b"RNC\x01"):
        with tempfile.TemporaryDirectory() as temp:
            out = Path(temp) / "unpacked"
            subprocess.run([decoder, path, out], check=True, stdout=subprocess.DEVNULL)
            return out.read_bytes()
    return data


def read_sheet(path, decoder):
    data = read_legacy(path.with_suffix(".dat"), decoder)
    table = list(struct.iter_unpack("<IBB", read_legacy(path.with_suffix(".tab"), decoder)))
    occurrences = Counter(offset for offset, _, _ in table)
    offsets = sorted(occurrences.keys() | {len(data)})
    ends = dict(zip(offsets, offsets[1:]))
    return [
        (width, height, data[offset:ends[offset]] if occurrences[offset] == 1 and offset in ends else b"")
        for offset, width, height in table
    ]


def game_palette(path):
    colours = path.read_bytes()
    if len(colours) != 768 or max(colours) > 64:
        raise ValueError(f"Expected a 256-colour VGA palette in {path}")
    return [min(value, 63) * 255 // 63 for value in colours]


def palette_image(colours):
    image = Image.new("P", (1, 1))
    image.putpalette(colours)
    return image


def decode_legacy_sprite(legacy, width, height):
    indices = np.zeros((height, width), dtype=np.uint8)
    coverage = np.zeros_like(indices)
    offset = 0
    for row, alpha in zip(indices, coverage):
        x = 0
        while True:
            run = struct.unpack_from("<b", legacy, offset)[0]
            offset += 1
            if run == 0:
                break
            if run > 0:
                length = max(0, min(run, width - x))
                values = np.frombuffer(legacy, dtype=np.uint8, offset=offset, count=length)
                row[x:x + length] = values
                alpha[x:x + length] = 255
                offset += run
            x += abs(run)
    return indices, coverage


def resample_legacy_sprite(legacy, width, height, palette):
    indices, coverage = decode_legacy_sprite(legacy, width, height)
    indexed = Image.frombytes("P", (width, height), indices.tobytes())
    indexed.putpalette(palette.getpalette())
    rgba = indexed.convert("RGBA")
    rgba.putalpha(Image.fromarray(coverage))
    return rgba.resize((width * SCALE, height * SCALE), Image.Resampling.BILINEAR)


def stone_texture(source, width, height):
    texture_height = round(source.height * width / source.width)
    texture = source.resize((width, texture_height), Image.Resampling.LANCZOS)
    crop_top = (texture_height - height) // 2
    return np.array(texture.crop((0, crop_top, width, crop_top + height)), dtype=np.float32)


def match_texture_join(stone, first, second, margin):
    blend = (0.5 + 0.5 * np.cos(np.linspace(-np.pi, np.pi, 2 * margin)))[None, :, None]
    stone[:, second - margin:second + margin] = (
        stone[:, second - margin:second + margin] * (1 - blend)
        + stone[:, first - margin:first + margin] * blend
    )


def chamfered_bevel(width, height, insets, cut):
    y, x = (np.indices((height, width), dtype=np.float32) + 0.5) / SCALE
    left, top, right, bottom = insets
    top, bottom = y - top, height / SCALE - bottom - y
    left, right = x - left, width / SCALE - right - x
    diagonal = np.sqrt(2)
    planes = np.stack((top, bottom, left, right,
                       (left + top - cut) / diagonal, (right + top - cut) / diagonal,
                       (left + bottom - cut) / diagonal, (right + bottom - cut) / diagonal))
    depth = planes.min(axis=0)
    light = np.array([1, 0.24, 0.66, 0.33, 0.9, 0.68, 0.42, 0.2])[planes.argmin(axis=0)]
    return depth, light


def bronze_bevel(stone, depth, light, width=1):
    # Gold-flecked bevel tapering into stone, with a narrow shadow at the lip.
    highlight = np.interp(depth / width, [0, 0.5, 1.1, 2.0, 3.7, 4.6, 5.4],
                         [0.37, 0.62, 0.52, 0.28, 0.14, -0.22, 0])
    return stone + (highlight * light)[:, :, None] * np.array([178, 135, 65])


def rgba_bevel(colour, depth):
    alpha = np.clip(depth * SCALE + 0.5, 0, 1)
    return np.dstack((np.clip(colour, 0, 255), alpha * 255)).astype(np.uint8)


def front_button_art(source):
    # Match the logical footprint of the three original frontbit sprites.
    left, middle, right = 120, 124, 127
    width, height = (left + middle + right) * SCALE, 46 * SCALE
    stone = stone_texture(source, width, height)

    # The middle can repeat on wide buttons or be omitted on short ones.
    first, second = left * SCALE, (left + middle) * SCALE
    match_texture_join(stone, first, second, 12 * SCALE)
    stone = stone * 1.1 + np.array([2, 1, 0])
    depth, light = chamfered_bevel(width, height, (5, 4, 5, 4.5), 10.5)
    plate = bronze_bevel(stone, depth, light)

    # The existing hover animation pulses from hot gold to the resting bevel.
    rim = np.clip(1 - np.abs(depth - 0.65) / 2.0, 0, 1) * (0.6 + 0.4 * light)
    sprites = {}
    for frame, strength in zip(FRONT_BUTTON_FRAMES, (1.0, 0.76, 0.50, 0.26, 0)):
        glow = (rim * strength)[:, :, None]
        colour = plate * (1 - glow) + np.array([249, 171, 58]) * glow
        colour[depth < 0] = np.array([117 + 60 * strength, 45 + 22 * strength, 15])
        rgba = rgba_bevel(colour, depth + 1.65 * strength)
        for part, (start, end) in enumerate(zip((0, first, second), (first, second, width))):
            sprites[frame + part] = Image.fromarray(rgba[:, start:end])
    return sprites


def front_list_art(source):
    # frontbit has four centre strips between the two edge pieces in each row.
    widths = [9, 108, 108, 108, 108, 9]
    seams = np.cumsum([0, *widths]) * SCALE
    width, repeat, cap = seams[-1], 66 * SCALE, 13 * SCALE
    margin = 14 * SCALE
    texture = stone_texture(source, width, repeat + 2 * margin) * 0.92
    match_texture_join(texture.swapaxes(0, 1), margin, margin + repeat, margin)
    middle = texture[margin:margin + repeat]
    short = middle[np.rint(np.linspace(0, repeat - 1, 22 * SCALE)).astype(int)]

    sprites = {}
    for first, stone, top, bottom in (
        (25, middle[-cap:], 0.25, -16), (33, short, -16, -16),
        (40, middle, -16, -16), (47, middle[:cap], -16, 0.25),
    ):
        depth, light = chamfered_bevel(width, len(stone), (0.25, top, 0.25, bottom), 6.5)
        rgba = rgba_bevel(bronze_bevel(stone, depth, light, 0.72), depth)
        for index, (start, end) in enumerate(zip(seams, seams[1:]), first):
            sprites[index] = Image.fromarray(rgba[:, start:end])

    # Tabs share identical centre sprites and meet the list without a bottom rim.
    left, centre, right, height = 15, 108, 9, 26
    width = (left + 2 * centre + right) * SCALE
    stone = stone_texture(source, width, height * SCALE) * 1.08
    first, second, third = np.array([left, left + centre, left + 2 * centre]) * SCALE
    match_texture_join(stone, first, second, 8 * SCALE)
    match_texture_join(stone, first, third, 8 * SCALE)
    depth, light = chamfered_bevel(width, height * SCALE, (6, 0.25, 0.25, -16), 6.5)
    rgba = rgba_bevel(bronze_bevel(stone, depth, light, 0.72), depth)
    sprites.update({74: Image.fromarray(rgba[:, :first]), 75: Image.fromarray(rgba[:, first:second]),
                    76: Image.fromarray(rgba[:, third:])})
    return sprites


def front_scrollbar_art(source):
    # A continuous recessed channel with distinct up/down caps and a bronze thumb.
    sprites = {}
    for index, height, top, bottom in (
        (31, 14, 0.25, -16), (53, 14, -16, 0.25), (39, 22, -16, -16), (46, 66, -16, -16),
    ):
        width = 26 * SCALE
        depth, light = chamfered_bevel(width, height * SCALE, (0.25, top, 0.25, bottom), 6.5)
        x = np.abs((np.arange(width) + 0.5) / SCALE - 13)
        track = np.interp(x, [0, 7.1, 7.7, 8.5, 9.4, 10.2], [5, 5, 12, 67, 38, 27])
        stone = np.broadcast_to(track[None, :, None] * np.array([1, 0.76, 0.37]), (height * SCALE, width, 3))
        base = Image.fromarray(rgba_bevel(bronze_bevel(stone, depth, light, 0.72), depth))
        sprites[index] = base
        if index in (31, 53):
            for hovered in (False, True):
                cap = base.copy()
                tip_y, foot_y = (4.0, 10.3) if index == 31 else (10.0, 3.7)
                points = [(13, tip_y), (19.8, foot_y), (6.2, foot_y)]
                ImageDraw.Draw(cap).polygon([(round(x * SCALE), round(y * SCALE)) for x, y in points],
                                            fill="#b7792e" if hovered else "#7f592c",
                                            outline="#efbb6c" if hovered else "#ac8451", width=2)
                sprites[index + hovered] = cap

    depth, light = chamfered_bevel(19 * SCALE, 16 * SCALE, (0.25, 0.25, 0.25, 0.25), 6.5)
    thumb = np.array(source.crop((290, 240, 290 + 19 * SCALE, 240 + 16 * SCALE)), dtype=np.float32)
    sprites[78] = Image.fromarray(rgba_bevel(bronze_bevel(thumb + 16, depth, light, 0.85), depth))
    sprites[91] = Image.fromarray(rgba_bevel(bronze_bevel(thumb + 32, depth, light, 0.85), depth))
    return sprites


def make_sheet(runtime, enhanced, art, palette):
    records = bytearray(len(runtime) * 12)
    pixels = bytearray()
    table_end = 8 + len(records)
    count = 0
    colours = np.array(palette.getpalette(), dtype=np.int32).reshape(256, 3)
    opaque_zero = int(np.argmin(np.sum((colours[1:] - colours[0]) ** 2, axis=1))) + 1
    front_art = {}
    if art.name == "frontbit.dat":
        with Image.open(FRONT_STONE) as image:
            stone = image.convert("RGB")
        front_art.update(front_button_art(stone))
        front_art.update(front_list_art(stone))
        front_art.update(front_scrollbar_art(stone))
    for index, (width, height, legacy) in enumerate(runtime):
        path = art / f"{index:04}.png"
        if not width or not height or not legacy:
            continue
        if index >= len(enhanced) or enhanced[index] != runtime[index]:
            continue
        if index in front_art and front_art[index].size == (width * SCALE, height * SCALE):
            rgba = front_art[index]
        # The existing door exports were made with the wrong palette.
        elif art.name.startswith("door") or (art.name == "frontbit.dat" and index in FRONT_PANELS):
            rgba = resample_legacy_sprite(legacy, width, height, palette)
        elif path.is_file():
            with Image.open(path) as image:
                aw, ah = image.size
                if aw < width or ah < height or abs(aw * height - ah * width) > max(width, height):
                    continue
                rgba = image.convert("RGBA")
                if rgba.size != (width * SCALE, height * SCALE):
                    rgba = rgba.resize((width * SCALE, height * SCALE), Image.Resampling.LANCZOS)
        else:
            continue
        if art.name in LANDVIEW_SHEETS:
            # The landview palette contains unrelated colours close to the interpolated
            # edges of the upscaled art. Keep the colours authored for this sprite.
            original, coverage = decode_legacy_sprite(legacy, width, height)
            used = np.unique(original[coverage != 0])
            if not used.size:
                continue
            used[used == 0] = opaque_zero
            restricted = np.pad(used, (0, 256 - used.size), mode="edge")
            indexed = rgba.convert("RGB").quantize(
                palette=palette_image(colours[restricted].ravel().tolist()), dither=Image.Dither.NONE)
            values = restricted[np.asarray(indexed)]
        else:
            indexed = rgba.convert("RGB").quantize(palette=palette, dither=Image.Dither.NONE)
            values = np.array(indexed, dtype=np.uint8)
        # Preserve opaque pixels mapped to index 0, which the sprite atlas reserves for transparency.
        values[values == 0] = opaque_zero
        values[np.asarray(rgba.getchannel("A")) < 128] = 0
        struct.pack_into("<III", records, index * 12, table_end + len(pixels),
                         width | (height << 16), zlib.crc32(legacy))
        pixels.extend(values.tobytes())
        count += 1
    return struct.pack("<4sI", b"NHS1", len(runtime)) + records + pixels, count


def legacy_window(raw, palette):
    width, height = 960, 720
    table_size = height * 4
    pixels = np.zeros((height, width), dtype=np.uint8)
    mask = np.zeros_like(pixels)
    for y in range(height):
        offset = table_size + struct.unpack_from("<I", raw, y * 4)[0]
        x = 0
        while x < width:
            solid = struct.unpack_from("<I", raw, offset)[0]
            offset += 4
            end = min(width, x + solid)
            pixels[y, x:end] = np.frombuffer(raw, dtype=np.uint8, count=end - x, offset=offset)
            mask[y, x:end] = 255
            offset += solid
            transparent = struct.unpack_from("<I", raw, offset)[0]
            if solid == 0 and transparent == 0:
                raise ValueError("Empty campaign window run")
            offset += 4
            x += solid + transparent

    image = Image.fromarray(pixels)
    image.putpalette(palette.getpalette())
    rgba = image.convert("RGBA")
    rgba.putalpha(Image.fromarray(mask))
    return rgba.resize((width * 2, height * 2), Image.Resampling.LANCZOS)


def add_screens(archive, runtime, original, hd, decoder):
    windows = (
        (f"campgns/keeporig_lnd/viframe{i:02}.dat", f"campgns/keeporig_lnd/rgmap{i:02}.pal", None)
        for i in range(22)
    )
    screens = (*SCREENS, *windows)
    emitted = set()
    for name, palette_name, art in screens:
        filename = runtime / name
        if not filename.is_file():
            continue
        legacy = read_legacy(filename, decoder)
        palette = (runtime / palette_name).read_bytes()
        if legacy != read_legacy(original / name, decoder) or palette != (original / palette_name).read_bytes():
            print(f"Skipping modified screen {name}")
            continue
        key = (zlib.crc32(legacy), zlib.crc32(palette))
        if key in emitted:
            continue
        emitted.add(key)
        colours = palette_image(game_palette(runtime / palette_name))
        if art is None:
            if filename.suffix == ".dat":
                image = legacy_window(legacy, colours)
            else:
                image = Image.frombytes("P", (320, 200), legacy)
                image.putpalette(colours.getpalette())
                image = image.convert("RGB").resize((1280, 800), Image.Resampling.BICUBIC)
            buffer = BytesIO()
            image.save(buffer, format="PNG")
            png = buffer.getvalue()
        else:
            png = (hd / "screens" / art).read_bytes()
            with Image.open(BytesIO(png)) as source:
                image = source.convert("RGB")
        width, height = image.size
        indexed = image.convert("RGB").quantize(palette=colours, dither=Image.Dither.NONE)
        header = struct.pack("<4sII", b"NHS3", width, height)
        archive.writestr(f"screens/{key[0]:08x}-{key[1]:08x}.dat", header + indexed.tobytes() + png)
        print(f"{name}: {width} × {height}")


def add_movies(archive, runtime, original, hd, output):
    for name in MOVIES:
        art = hd / "movies" / f"{name}.webm"
        if not art.is_file() or not (runtime / "ldata" / name).is_file():
            continue
        source = (runtime / "ldata" / name).read_bytes()
        if source != (original / "ldata" / name).read_bytes() or source[:4] not in (b"SMK2", b"SMK4"):
            print(f"Skipping modified movie {name}")
            continue
        width, height = struct.unpack_from("<II", source, 4)
        archive.writestr(f"movies/{name}.sig", struct.pack("<4sIIII", b"NHM1", len(source), zlib.crc32(source), width, height))
        output.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(art, output / art.name)
        print(f"{name}: HD movie")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("enhanced", type=Path, help="KeeperFX Enhanced project directory")
    parser.add_argument("game_data", type=Path, help="Keeper Nexus runtime data directory")
    parser.add_argument("output", type=Path, help="Destination for nexus-hd-ui.zip")
    args = parser.parse_args()

    texturepack = args.enhanced / "assets/KeeperFX-texturepack"
    hd = texturepack / "packs/DK HD"
    decoder = texturepack / "tools/dernc"
    original = args.enhanced / "KeeperFX"
    frontend_palette = palette_image(game_palette(args.game_data / "ldata/front.pal"))
    if frontend_palette.getpalette() != game_palette(original / "ldata/front.pal"):
        raise ValueError("The Enhanced and Nexus frontend palettes differ")

    legacy_bg = read_legacy(args.game_data / "ldata/front.raw", decoder)
    if len(legacy_bg) != 640 * 480 or legacy_bg != read_legacy(original / "ldata/front.raw", decoder):
        raise ValueError("The Nexus menu background does not match the Enhanced source")
    with Image.open(hd / "screens/front.raw.png") as image:
        width, height = image.size
        background_rgba = image.convert("RGBA")
        background = image.convert("RGB").quantize(palette=frontend_palette, dither=Image.Dither.NONE)

    args.output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=args.output.parent, delete=False) as temp:
        archive_path = Path(temp.name)
    try:
        with zipfile.ZipFile(archive_path, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as archive:
            background_header = struct.pack("<III", zlib.crc32(legacy_bg), width, height)
            archive.writestr("front.raw", b"NHB1" + background_header + background.tobytes())
            archive.writestr("front.rgba", b"NHB2" + background_header + background_rgba.tobytes())
            print(f"front.raw: {width} × {height}")
            for (folder, palette_name), names in SHEETS.items():
                colours = game_palette(args.game_data / palette_name)
                if colours != game_palette(original / palette_name):
                    print(f"Skipping modified sprite palette {palette_name}")
                    continue
                palette = palette_image(colours)
                for name in names:
                    source_path = original / folder / name
                    runtime_path = args.game_data / folder / name
                    if not source_path.with_suffix(".tab").is_file() or not runtime_path.with_suffix(".tab").is_file():
                        continue
                    source = read_sheet(source_path, decoder)
                    runtime = read_sheet(runtime_path, decoder)
                    art = hd / "gui" / f"{name}.dat"
                    data, count = make_sheet(runtime, source, art, palette)
                    if count:
                        archive.writestr(f"{name}.dat", data)
                        print(f"{name}: {count} compatible sprites")
            add_screens(archive, args.game_data, original, hd, decoder)
            add_movies(archive, args.game_data, original, hd, args.output.parent / "nexus-hd-movies")
        archive_path.chmod(0o644)
        archive_path.replace(args.output)
    finally:
        archive_path.unlink(missing_ok=True)


if __name__ == "__main__":
    main()
