#!/usr/bin/env python3
"""Rasterize a locally supplied DungeonKeeperII family for Keeper Nexus."""

import argparse
import struct
import tempfile
import unicodedata
from io import BytesIO
from pathlib import Path
from typing import NamedTuple
from zipfile import ZIP_DEFLATED, ZipFile

from fontTools.ttLib import TTFont
from PIL import Image, ImageDraw, ImageFont


SCALE = 4
WHITE_DIGITS = 0xF000


class TextStyle(NamedTuple):
    height: int
    cap_height: int
    baseline: int
    ink: int
    shadow: int = 0
    face: str = "Regular"
    white_digits: int = 0


STYLES = {
    "frontft1.dat": TextStyle(38, 22, 29, 233, 1, "Bold"),
    "frontft2.dat": TextStyle(26, 15, 20, 235, 1),
    "frontft3.dat": TextStyle(26, 15, 20, 248, 1, "Bold"),
    "frontft4.dat": TextStyle(26, 15, 20, 241, 1),
    # The landview palette uses index 1 for pale gold and 250 for the shadow.
    "netfont.dat": TextStyle(11, 8, 9, 1, 250, "Bold", 1),
    "font1-32.dat": TextStyle(6, 5, 5, 1, face="Bold"),
    "font1-64.dat": TextStyle(11, 8, 9, 1, face="Bold"),
    "font2-32.dat": TextStyle(11, 8, 9, 75, 1, "Bold", 235),
    "font2-64.dat": TextStyle(22, 14, 17, 75, 1, "Regular", 235),
    "sidebar-11": TextStyle(11, 8, 9, 255, face="Bold"),
    "sidebar-13": TextStyle(13, 9, 10, 255, face="Bold"),
    "sidebar-15": TextStyle(15, 11, 12, 255, face="Bold"),
    "sidebar-20": TextStyle(20, 14, 16, 255),
    "sidebar-24": TextStyle(24, 17, 19, 255),
}


def load_face(archive, name):
    entry = f"DungeonKeeperII/DungeonKeeperII {name}/DungeonKeeperII {name}.ttf"
    data = archive.read(entry)
    with TTFont(BytesIO(data)) as font:
        codepoints = sorted(code for code in font.getBestCmap() if not unicodedata.category(chr(code)).startswith("C"))
    if not set(range(32, 127)).issubset(codepoints):
        raise ValueError(f"{name} is missing printable ASCII characters")
    return data, codepoints


def choose_font(data, codepoints, style):
    reference = ImageFont.truetype(BytesIO(data), 128)
    _, top, _, bottom = reference.getbbox("H", anchor="ls")
    size = round(style.cap_height * SCALE * 128 / (bottom - top))
    available = style.height * SCALE - (SCALE // 2 if style.shadow else 0)
    while True:
        font = ImageFont.truetype(BytesIO(data), size)
        bounds = [font.getbbox(chr(code), anchor="ls") for code in codepoints]
        ascent = max(-top for _, top, _, _ in bounds)
        descent = max(bottom for _, _, _, bottom in bounds)
        if ascent + descent <= available:
            baseline = min(available - descent, max(ascent, style.baseline * SCALE))
            return font, baseline
        size = min(size - 1, size * available // (ascent + descent))


def sprite_runs(image):
    width, height = image.size
    pixels = image.tobytes()
    data = bytearray()
    for y in range(height):
        row = pixels[y * width:(y + 1) * width]
        x = 0
        while x < width:
            start = x
            opaque = row[x] != 0
            x += 1
            while x < width and (row[x] != 0) == opaque:
                x += 1
            length = x - start
            data.append(length if opaque else 256 - length)
            if opaque:
                data.extend(row[start:x])
        data.append(0)
    return data


def glyph(font, baseline, character, style, ink):
    left, _, right, _ = font.getbbox(character, anchor="ls")
    inset = max(0, -left)
    shadow_offset = SCALE // 2 if style.shadow else 0
    advance = max(font.getlength(character) + inset, right + inset + shadow_offset)
    width = max(1, round((advance + 1) / SCALE))
    if width * SCALE < right + inset + shadow_offset:
        width += 1
    if width > 120:
        raise ValueError(f"Glyph {character!r} is too wide for a sprite")

    canvas_size = (width * SCALE, style.height * SCALE)
    face = Image.new("L", canvas_size)
    ImageDraw.Draw(face).text((inset, baseline), character, fill=255, font=font, anchor="ls")
    shadow = Image.new("L", canvas_size)
    if shadow_offset:
        shadow.paste(face, (shadow_offset, shadow_offset))

    def indexed(ink_mask, shadow_mask, threshold):
        indices = shadow_mask.point([style.shadow if value >= threshold else 0 for value in range(256)])
        indices.paste(ink, mask=ink_mask.point([255 if value >= threshold else 0 for value in range(256)]))
        return indices

    logical_size = (width, style.height)
    hd = indexed(face, shadow, 127)
    base = indexed(face.resize(logical_size, Image.Resampling.LANCZOS),
                   shadow.resize(logical_size, Image.Resampling.LANCZOS), 88 if style.height <= 13 else 110)
    return width, sprite_runs(base), hd.tobytes()


def make_font(style, data, codepoints):
    font, baseline = choose_font(data, codepoints, style)
    glyphs = [(code, chr(code), style.ink) for code in codepoints]
    if style.white_digits:
        glyphs.extend((WHITE_DIGITS + i, str(i), style.white_digits) for i in range(10))
    glyphs.sort()
    table = bytearray()
    pixels = bytearray()
    table_end = 8 + len(glyphs) * 16
    for code, character, ink in glyphs:
        width, runs, hd = glyph(font, baseline, character, style, ink)
        table.extend(struct.pack("<IIII", code, width | (style.height << 16), table_end + len(pixels), len(runs)))
        pixels.extend(runs)
        pixels.extend(hd)
    return struct.pack("<4sI", b"NPF1", len(glyphs)) + table + pixels


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("font_zip", type=Path)
    parser.add_argument("output", type=Path, help="Runtime fxdata/nexus-font.zip")
    args = parser.parse_args()

    with ZipFile(args.font_zip) as archive:
        faces = {style: load_face(archive, style) for style in ("Regular", "Bold")}
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=args.output.parent, delete=False) as temp:
        destination = Path(temp.name)
    try:
        with ZipFile(destination, "w", compression=ZIP_DEFLATED, compresslevel=9) as archive:
            for name, style in STYLES.items():
                payload = make_font(style, *faces[style.face])
                archive.writestr(name, payload)
                if name.startswith("frontft"):
                    archive.writestr(name.replace(".dat", "-64.dat"), payload)
        destination.chmod(0o644)
        destination.replace(args.output)
    finally:
        destination.unlink(missing_ok=True)


if __name__ == "__main__":
    main()
