#!/usr/bin/env python3
"""Pack creature portraits and compact icons for the Nexus UI."""

import argparse
import io
import json
import math
from pathlib import Path
import re
import struct
from zipfile import ZIP_DEFLATED, ZipFile

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageEnhance, ImageFilter, ImageFont

from creature_glyphs import GLYPHS, draw_glyph


ROOT = Path(__file__).resolve().parents[1]
# Related elemental models share silhouettes. Use different viewpoints, light and tint.
VARIANTS = {
    "WFTO_EMBERLING": (.62, (255, 194, 55), .33),
    "WFTO_EMBER_DEMON": (-.50, (230, 75, 34), .37),
    "WFTO_FROSTLING": (.68, (88, 216, 164), .38),
    "WFTO_FROST_WEAVER": (-.65, (134, 203, 255), .20),
    "WFTO_SPARKLING": (.63, (247, 156, 228), .30),
    "WFTO_THUNDERLING": (-.66, (121, 125, 255), .42),
    "WFTO_REVENANT": (-.43, (87, 194, 135), .76),
    "WFTO_WRAITH": (.53, (192, 169, 255), .38),
    "WFTO_SHADOW": (-.50, (140, 126, 167), .34),
    "WFTO_BANSHEE": (-.46, (106, 204, 201), .32),
}
SPRITE_CROPS = {"TORTURER": .71, "PHALANX": 1.0, "SCAVENGER_EYE": .82, "SCAVENGER_NERVE": 1.0}
SMALL_ELEMENTALS = {"WFTO_EMBERLING", "WFTO_FROSTLING", "WFTO_SPARKLING"}
LABELS = {
    "BUG": "Beetle", "DWARFA": "Dwarf", "HORNY": "Horned Reaper",
    "DK2_BLACKKNIGHT": "Black Knight", "DK2_DARKANGEL": "Dark Angel", "DK2_DARKELF": "Dark Elf",
    "DK2_FIREFLYQUEEN": "Firefly Queen", "DK2_MOTHERCHICK": "Mother Chick",
}
CANVAS = 216
ICON_SIZES = (80, 80, 144)
ICON_RECORD_BYTES = sum(size * size for size in ICON_SIZES)
COMPACT_ICON_BYTES = sum(size * size for size in ICON_SIZES[:2])
WIDE = {
    "BIRD", "BUG", "FLY", "HELL_HOUND", "SPIDER", "SPIDERLING", "TENTACLE",
    "WFTO_BAFU", "WFTO_BEHEMOTH", "WFTO_FROST_WEAVER", "WFTO_SHADOW", "WFTO_SKARG",
}
AIRBORNE = {
    "DRAGON", "FAIRY", "GHOST", "WFTO_BANSHEE", "WFTO_COLOSSUS",
    "WFTO_EMBER_DEMON", "WFTO_EMBERLING", "WFTO_FROSTLING", "WFTO_OCULUS",
    "WFTO_SPARKLING", "WFTO_THUNDERLING", "WFTO_WRAITH",
}


def roster(runtime):
    mods = []
    order = runtime / "mods/load_order.cfg"
    if order.is_file():
        for line in order.read_text().splitlines():
            name = line.split(";", 1)[0].strip()
            if name and not name.startswith("["):
                mods.append(runtime / "mods" / name)

    species = []
    for source in (runtime / "fxdata/creature.cfg", *(mod / "fxdata/creature.cfg" for mod in mods)):
        if not source.is_file():
            continue
        for match in re.finditer(r"^\s*Creatures(Append)?[ \t]*=[ \t]*([^\n;]+)", source.read_text(), re.MULTILINE | re.IGNORECASE):
            if not match[1]:
                species.clear()
            for code in match[2].split():
                if code not in species:
                    species.append(code)
    if not species or len(species) > 256 or any(not re.fullmatch(r"[A-Z0-9_]{1,63}", code) for code in species):
        raise ValueError("unexpected installed creature roster")
    return sorted(species), mods


def model_asset(code, directories):
    for folder in reversed(directories):
        if (folder / f"{code.lower()}.knm").is_file():
            return folder / f"{code.lower()}.knm"
    return None


def read_model(path):
    data = path.read_bytes()
    magic, vertices, triangles, _, _, texture = struct.unpack_from("<8sHHHH32s", data)
    offset = 48
    if magic == b"KNCRMD03":
        vertices, triangles = struct.unpack_from("<II", data, offset)
        offset += 8
    elif magic not in (b"KNCRMD01", b"KNCRMD02"):
        raise ValueError(f"unsupported mesh {path}")
    records = np.frombuffer(data, dtype="<u2", count=vertices * 5, offset=offset).reshape(-1, 5)
    points = records[:, :3].view("<i2").astype(np.float32)
    if magic == b"KNCRMD03":
        points /= 16
    faces_offset = offset + vertices * (10 if magic == b"KNCRMD02" else 18)
    faces = np.frombuffer(data, dtype="<u2", count=triangles * 3, offset=faces_offset).reshape(-1, 3)
    texture = path.with_name(texture.rstrip(b"\0").decode())
    with Image.open(texture) as source:
        albedo = np.asarray(source.convert("RGB"))
    return points, records[:, 3:].astype(np.float32) / 65535, faces, albedo


def render_portrait(code, path):
    pts, uv, tris, albedo = read_model(path)
    yaw, tint, amount = VARIANTS.get(code, (-.48, (0, 0, 0), 0))
    right = pts[:, 0] * math.cos(yaw) - pts[:, 1] * math.sin(yaw)
    forward = pts[:, 0] * math.sin(yaw) + pts[:, 1] * math.cos(yaw)
    # Slightly above eye level. The north-facing models look toward negative Y.
    up = pts[:, 2] + forward * .14
    depth = forward - pts[:, 2] * .14
    high = float(np.quantile(pts[:, 2], .995))
    low = float(pts[:, 2].min())
    height = max(high - low, 1)
    if code in WIDE:
        region = np.ones(len(pts), dtype=bool)
        intended_height = height * 1.08
        mid_y = (np.quantile(up, .985) + np.quantile(up, .030)) / 2
    elif code in AIRBORNE:
        region = pts[:, 2] > low + height * .30
        intended_height = height * .86
    else:
        region = pts[:, 2] > low + height * .61
        intended_height = height * .53
    left, rightmost = np.quantile(right[region], [.028, .972])
    scale = CANVAS * (.70 if code in SMALL_ELEMENTALS else .84) / max(intended_height, (rightmost - left) * 1.04)
    if code not in WIDE:
        top_margin = CANVAS * (.19 if code in SMALL_ELEMENTALS else .135)
        mid_y = np.quantile(up, .997) - (CANVAS / 2 - top_margin) / scale
    mid_x = (left + rightmost) / 2
    coords = np.column_stack((CANVAS / 2 + (right - mid_x) * scale, CANVAS / 2 - (up - mid_y) * scale))
    canvas = np.zeros((CANVAS, CANVAS, 4), dtype=np.uint8)
    zbuffer = np.full((CANVAS, CANVAS), np.inf, dtype=np.float32)

    a3, b3, c3 = pts[tris].transpose((1, 0, 2))
    normal = np.cross(b3 - a3, c3 - a3)
    normals = normal / np.maximum(np.linalg.norm(normal, axis=1, keepdims=True), 1)
    key = np.abs(normals @ np.array([-.58, -.63, .52]))
    paint = (.60 + .57 * key)[:, None] * np.array([1.08, 1.00, .92])
    for shade, triangle in zip(paint, tris):
        (ax, ay), (bx, by), (cx, cy) = coords[triangle]
        x0 = max(0, math.floor(min(ax, bx, cx)))
        x1 = min(CANVAS, math.ceil(max(ax, bx, cx)))
        y0 = max(0, math.floor(min(ay, by, cy)))
        y1 = min(CANVAS, math.ceil(max(ay, by, cy)))
        denominator = (by - cy) * (ax - cx) + (cx - bx) * (ay - cy)
        if denominator == 0 or x0 >= x1 or y0 >= y1:
            continue
        yy, xx = np.ogrid[y0:y1, x0:x1]
        a = ((by - cy) * (xx + .5 - cx) + (cx - bx) * (yy + .5 - cy)) / denominator
        b = ((cy - ay) * (xx + .5 - cx) + (ax - cx) * (yy + .5 - cy)) / denominator
        c = 1 - a - b
        distance = a * depth[triangle[0]] + b * depth[triangle[1]] + c * depth[triangle[2]]
        current = zbuffer[y0:y1, x0:x1]
        take = (a >= 0) & (b >= 0) & (c >= 0) & (distance < current)
        if not take.any():
            continue
        current[take] = distance[take]
        tex = a[take, None] * uv[triangle[0]] + b[take, None] * uv[triangle[1]] + c[take, None] * uv[triangle[2]]
        u = np.clip((tex[:, 0] * (albedo.shape[1] - 1)).astype(int), 0, albedo.shape[1] - 1)
        v = np.clip((tex[:, 1] * (albedo.shape[0] - 1)).astype(int), 0, albedo.shape[0] - 1)
        colour = np.power(albedo[v, u] / 255, .78) * 255 * shade
        if amount:
            minimum = .47 if code == "WFTO_REVENANT" else .27
            ink = np.maximum(minimum, colour.max(axis=1) / 255)[:, None]
            colour = colour * (1 - amount) + ink * np.array(tint) * shade * amount
        block = canvas[y0:y1, x0:x1]
        block[take, :3] = np.clip(colour, 0, 255).astype(np.uint8)
        block[take, 3] = 255
    return Image.fromarray(canvas)


def compose_sprite(image, crop):
    bounds = image.getbbox()
    if not bounds:
        raise ValueError("empty portrait")
    image = image.crop(bounds)
    image = image.crop((0, 0, image.width, round(image.height * crop)))
    ratio = 168 / max(image.size)
    image = image.resize(tuple(round(n * ratio) for n in image.size), Image.Resampling.LANCZOS)
    coloured = ImageEnhance.Color(image.convert("RGB")).enhance(1.12)
    coloured = ImageEnhance.Contrast(coloured).enhance(1.08)
    coloured.putalpha(image.getchannel("A"))
    result = Image.new("RGBA", (CANVAS, CANVAS))
    result.alpha_composite(coloured, ((CANVAS - image.width) // 2, (CANVAS - image.height) // 2))
    return result


def mod_portrait(code, mods):
    for mod in reversed(mods):
        config = next((p for p in (mod / "creatrs").glob("*.cfg") if p.stem.upper() == code), None)
        if not config:
            continue
        contents = config.read_text()
        match = re.search(r"^QuerySymbol\s*=\s*(\S+)", contents, re.MULTILINE | re.IGNORECASE)
        stand = re.search(r"^Stand\s*=\s*(\S+)", contents, re.MULTILINE | re.IGNORECASE)
        if not match:
            continue
        for path in sorted((mod / "fxdata").glob("*.zip")):
            with ZipFile(path) as archive:
                if "icons.json" not in archive.namelist():
                    continue
                for icon in json.loads(archive.read("icons.json")):
                    if icon.get("name", "").upper() == match[1].upper():
                        files = icon["file"]
                        source = files[0] if isinstance(files, list) else files
                        crop = 1.0
                        if code in SPRITE_CROPS and stand and "sprites.json" in archive.namelist():
                            entries = json.loads(archive.read("sprites.json"))
                            posed = next((entry for entry in entries if entry["name"].upper() == stand[1].upper()), None)
                            if posed and posed.get("fp"):
                                directions = posed["fp"]
                                source = directions[min(1, len(directions) - 1)][0]["file"]
                                crop = SPRITE_CROPS[code]
                        # Some Workshop metadata differs from its ZIP entry only in case.
                        if source not in archive.namelist():
                            source = next((name for name in archive.namelist() if name.casefold() == source.casefold()), source)
                        with Image.open(io.BytesIO(archive.read(source))) as image:
                            return compose_sprite(image.convert("RGBA"), crop)
    raise ValueError(f"no installed model or portrait for {code}")


def floating_spirit():
    # A luminous face held inside a curl of vapour.
    y, x = np.mgrid[0:CANVAS, 0:CANVAS].astype(float) / CANVAS
    theta = np.arctan2((y - .47) * 1.12, x - .48)
    radius = np.hypot((y - .47) * 1.12, x - .48)
    curl = .20 + .040 * np.sin(theta * 2 + 1.1) + .035 * np.sin(theta - .68)
    rim = np.exp(-((radius - curl) / .037) ** 2) * (.78 + .22 * np.cos(theta + 1.4))
    face = np.exp(-(((x - .48) / .14) ** 2 + ((y - .45) / .18) ** 2))
    trail = np.exp(-(((x - (.49 + .14 * np.sin(y * 8.5))) / .08) ** 2 + ((y - .67) / .20) ** 2))
    eyes = sum(np.exp(-(((x - cx) / .021) ** 2 + ((y - .425) / .023) ** 2)) for cx in (.417, .536))
    img = np.zeros((CANVAS, CANVAS, 4), dtype=np.uint8)
    for channel, (base, edge, light) in enumerate(((69, 120, 180), (97, 143, 165), (151, 155, 170))):
        img[:, :, channel] = np.clip(base + edge * rim + light * eyes, 0, 255)
    img[:, :, 3] = np.clip((.83 * rim + .86 * face + .72 * trail + eyes) * 255, 0, 255)
    return Image.fromarray(img)


def badge(portrait, outline=True):
    art = Image.new("RGBA", (CANVAS, CANVAS))
    draw = ImageDraw.Draw(art)
    def rim(inset, colour):
        lo, hi, cut = inset, CANVAS - inset - 1, 32
        draw.polygon([(lo + cut, lo), (hi - cut, lo), (hi, lo + cut), (hi, hi - cut),
                      (hi - cut, hi), (lo + cut, hi), (lo, hi - cut), (lo, lo + cut)], fill=colour)
    rim(7, (24, 15, 12, 255))
    rim(10, (152, 108, 50, 255))
    rim(13, (70, 42, 25, 255))
    rim(17, (24, 19, 19, 255))
    rim(21, (46, 31, 25, 255))
    draw.line([(42, 11), (CANVAS - 43, 11)], fill=(231, 182, 102, 255), width=3)
    draw.line([(11, 43), (42, 12)], fill=(192, 137, 73, 255), width=3)
    mask = Image.new("L", art.size)
    ImageDraw.Draw(mask).polygon([(52, 21), (163, 21), (194, 52), (194, 163),
                                 (163, 194), (52, 194), (21, 163), (21, 52)], fill=255)
    if outline:
        # Give dark creatures a visible silhouette without painting over details.
        silhouette = portrait.getchannel("A").resize((108, 108), Image.Resampling.LANCZOS)
        silhouette = silhouette.filter(ImageFilter.MaxFilter(5)).resize(art.size, Image.Resampling.BILINEAR)
        border = Image.new("RGBA", art.size, (164, 105, 59))
        border.putalpha(ImageChops.multiply(ImageEnhance.Brightness(silhouette).enhance(.60), mask))
        art.alpha_composite(border)
    portrait.putalpha(ImageChops.multiply(portrait.getchannel("A"), mask))
    art.alpha_composite(portrait)
    return art


def glyph_badges():
    for code, name, mark, palette in GLYPHS:
        source = draw_glyph(mark, palette).resize((CANVAS - 16, CANVAS - 16), Image.Resampling.LANCZOS)
        glyph = Image.new("RGBA", (CANVAS, CANVAS))
        glyph.alpha_composite(source, (8, 8))
        yield code, name, badge(glyph, outline=False)


def as_game_pixels(image, size, palette):
    pixels = np.asarray(image.resize((size, size), Image.Resampling.LANCZOS))
    opaque = pixels[:, :, 3] >= 110
    rgb = pixels[opaque, :3].astype(np.int32)
    indices = np.zeros((size, size), dtype=np.uint8)
    # Palette index zero is reserved for transparency. Compute distances in chunks.
    chosen = []
    for start in range(0, len(rgb), 4096):
        distances = rgb[start:start+4096, None, :] - palette[None, :, :]
        chosen.extend(np.argmin(np.sum(distances * distances, axis=2), axis=1) + 1)
    indices[opaque] = chosen
    return indices.tobytes()


def read_icon_records(path):
    if not path.is_file():
        return {}
    with ZipFile(path) as archive:
        data = archive.read("icons.bin")
    magic, count = struct.unpack_from("<4sI", data)
    names_end = 8 + 64 * count
    if magic != b"NCI1" or not 0 < count <= 256 or len(data) != names_end + count * ICON_RECORD_BYTES:
        raise ValueError(f"invalid creature icon archive: {path}")
    records = {}
    for index in range(count):
        name = data[8 + 64 * index:8 + 64 * (index + 1)].rstrip(b"\0").decode("ascii")
        start = names_end + index * ICON_RECORD_BYTES
        records[name] = data[start:start + ICON_RECORD_BYTES]
    return records


def portrait_tile(path):
    size = ICON_SIZES[2]
    with Image.open(path) as source:
        image = source.convert("RGBA")
    image.thumbnail((size, size), Image.Resampling.LANCZOS)
    tile = Image.new("RGBA", (size, size), (12, 10, 10, 255))
    tile.alpha_composite(image, ((size - image.width) // 2, (size - image.height) // 2))
    return tile


def artwork_records(names, game, portraits, palette):
    previous = read_icon_records(game / "fxdata/nexus-creature-icons.zip")
    sources = {path.stem: path for path in portraits.glob("*.png") if path.stem in names}
    if not sources:
        raise ValueError(f"no installed portrait artwork found in {portraits}")
    records = {}
    for code in names:
        source = sources.get(code)
        original = previous.get(code)
        if source is None:
            if original is not None:
                records[code] = original
            continue
        tile = portrait_tile(source)
        if original is not None:
            compact = original[:COMPACT_ICON_BYTES]
        else:
            disabled = ImageEnhance.Brightness(ImageEnhance.Color(tile).enhance(.12)).enhance(.68)
            compact = as_game_pixels(tile, ICON_SIZES[0], palette) + as_game_pixels(disabled, ICON_SIZES[1], palette)
        records[code] = compact + as_game_pixels(tile, ICON_SIZES[2], palette)
    return records


def write_archive(path, records):
    result = bytearray(struct.pack("<4sI", b"NCI1", len(records)))
    for code in records:
        result.extend(struct.pack("<64s", code.encode()))
    for record in records.values():
        result.extend(record)
    with ZipFile(path, "w", ZIP_DEFLATED, compresslevel=9) as archive:
        archive.writestr("icons.bin", result)


def contact_sheet(entries, path):
    width, height, columns = 154, 146, 8
    rows = math.ceil(len(entries) / columns)
    sheet = Image.new("RGB", (width * columns, height * rows), (23, 19, 20))
    draw = ImageDraw.Draw(sheet)
    font = ImageFont.load_default(size=12)
    for index, (code, image) in enumerate(entries):
        x, y = (index % columns) * width, (index // columns) * height
        thumb = image.resize((108, 108), Image.Resampling.LANCZOS)
        sheet.paste(thumb, (x + 23, y + 4), thumb)
        title = code
        if code.isupper():
            title = LABELS.get(code, code.removeprefix("WFTO_").removeprefix("DK2_").replace("_", " ").title())
        draw.text((x + width / 2, y + 123), title, anchor="mm", font=font, fill="#e2c9a8")
    sheet.save(path)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--game", default=ROOT / "out/stock-run", type=Path)
    parser.add_argument("--out", default=ROOT / "config/fxdata/nexus-creature-icons.zip", type=Path)
    parser.add_argument("--portraits", type=Path, help="Import PNGs named by creature ID and retain existing compact icons")
    parser.add_argument("--preview", type=Path)
    parser.add_argument("--glyph-preview", type=Path, help="Preview the installed roster's compact glyphs")
    args = parser.parse_args()
    names, mods = roster(args.game)
    model_dirs = [args.game / "fxdata/models", *(mod / "fxdata/models" for mod in mods)]
    palette = np.frombuffer((args.game / "data/palette.dat").read_bytes(), dtype=np.uint8).astype(np.int32).reshape(256, 3)
    palette = palette[1:] * 255 // 63
    if args.portraits is not None:
        records = artwork_records(names, args.game, args.portraits, palette)
        write_archive(args.out, records)
        print(f"Wrote {len(records)} creature icon records", flush=True)
        return
    records = {}
    previews = []
    glyphs = list(glyph_badges())
    compact_icons = {code: glyph for code, _, glyph in glyphs if code is not None}
    for code in names:
        model = model_asset(code, model_dirs)
        portrait = render_portrait(code, model) if model else floating_spirit() if code == "FLOATING_SPIRIT" else mod_portrait(code, mods)
        icon = badge(portrait)
        compact = compact_icons.get(code, icon)
        disabled = ImageEnhance.Color(compact).enhance(.12)
        disabled = ImageEnhance.Brightness(disabled).enhance(.68)
        records[code] = b"".join(as_game_pixels(image, size, palette)
                                 for image, size in zip((compact, disabled, icon), ICON_SIZES))
        previews.append((code, icon))
        print(code, flush=True)
    write_archive(args.out, records)
    if args.preview:
        contact_sheet(previews, args.preview)
    if args.glyph_preview:
        installed = set(names)
        entries = [(name, glyph) for code, name, glyph in glyphs if code in installed]
        contact_sheet(sorted(entries, key=lambda entry: entry[0].casefold()), args.glyph_preview)
    print(f"Wrote {len(names)} creature icons", flush=True)


if __name__ == "__main__":
    main()
