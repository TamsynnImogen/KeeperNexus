#!/usr/bin/env python3
"""Build the original Casino carpet and card table."""

from pathlib import Path
import random
import struct

from PIL import Image, ImageDraw


def paint():
    image = Image.new("RGB", (512, 512), (60, 41, 24))
    pixels = image.load()
    rng = random.Random(43)
    for y in range(256):
        for x in range(256):
            weave = rng.randint(-6, 6) + (x + y) % 3
            pixels[x, y] = 65 + weave, 28 + weave, 38 + weave

    draw = ImageDraw.Draw(image)
    for inset, colour, width in ((5, "#32212d", 4), (10, "#b18647", 2), (15, "#805333", 1)):
        draw.rectangle((inset, inset, 255-inset, 255-inset), outline=colour, width=width)
    for y in (47, 101, 155, 209):
        for x in (47, 101, 155, 209):
            draw.polygon(((x, y-13), (x+10, y), (x, y+13), (x-10, y)), outline="#986549")
            draw.line((x-3, y, x+3, y), fill="#d29c53", width=1)
    draw.rectangle((259, 3, 509, 253), fill="#28564b", outline="#bc9a55", width=12)
    draw.rounded_rectangle((281, 23, 487, 231), radius=19, outline="#64977a", width=4)
    draw.arc((309, 56, 459, 213), 195, 345, fill="#cfbe73", width=4)
    for x, y in ((327, 124), (370, 77), (418, 111), (447, 156)):
        draw.ellipse((x-8, y-8, x+8, y+8), outline="#7ba58a", width=2)
    draw.rectangle((3, 260, 508, 381), fill="#523720")
    for y in range(268, 380, 15):
        colour = ["#66401f", "#4a2e1b", "#785029"][(y // 15) % 3]
        draw.line((7, y, 505, y+8), fill=colour, width=4)
    draw.rectangle((3, 261, 508, 273), fill="#a66c32")
    draw.rectangle((3, 371, 508, 380), fill="#1c1715")
    draw.rectangle((3, 389, 508, 509), fill="#cba459", outline="#724d28", width=5)
    return image


def pack_mesh(panels):
    vertices = []
    faces = []
    for corners, uv, shade in panels:
        left, top, right, bottom = uv
        bounds = ((left, top), (right, top), (right, bottom), (left, bottom))
        start = len(vertices)
        for point, (u, v) in zip(corners, bounds):
            vertices.append((*point, round(u*65535/511), round(v*65535/511)))
        faces.extend(((start, start+2, start+1, shade), (start, start+3, start+2, shade)))
    return (struct.pack("<HHH", len(vertices), len(faces), 0)
            + b"".join(struct.pack("<hhhHH", *vertex) for vertex in vertices)
            + b"".join(struct.pack("<HHHB", *face) for face in faces))


def top(x0, y0, x1, y1, z):
    return ((x0,y0,z), (x1,y0,z), (x1,y1,z), (x0,y1,z))


def table():
    felt = (262, 6, 506, 250)
    wood = (10, 263, 500, 379)
    brass = (8, 394, 501, 502)
    shape = []

    def box(x0, y0, x1, y1, z0, z1, top_uv, side_uv):
        lower = top(x0,y0,x1,y1,z0)
        upper = top(x0,y0,x1,y1,z1)
        shape.append((upper, top_uv, 232))
        for i, shade in enumerate((190, 221, 205, 180)):
            j = (i+1) % 4
            shape.append(((lower[i], lower[j], upper[j], upper[i]), side_uv, shade))

    box(-175,-108,175,108,138,160,felt,brass)
    for x in (-124,124):
        for y in (-70,70):
            box(x-17,y-17,x+17,y+17,0,138,wood,wood)
    for x,y,z in ((82,-30,170), (91,-4,166), (-66,22,169)):
        box(x-8,y-8,x+8,y+8,160,z,brass,brass)
    return shape


def main():
    root = Path(__file__).resolve().parent.parent / "config/fxdata"
    paint().save(root / "nexus-casino.png", optimize=True)
    floor = [(top(-384,-384,384,384,0), (0,0,255,255), 255)]
    (root / "nexus-casino.dat").write_bytes(b"KNWCASN1" + pack_mesh(floor) + pack_mesh(table()))


if __name__ == "__main__":
    main()
