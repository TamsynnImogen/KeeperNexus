#!/usr/bin/env python3
"""Draw the Keeper Nexus sidebar emblems and save transparent icon atlases."""

from math import cos, pi, sin
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFilter

SIZE = 128
DRAW_SIZE = SIZE * 3
UNIT = DRAW_SIZE / 100
GOLD = ((245, 216, 143), (198, 139, 70), (129, 77, 34))
GLASS = ((201, 225, 143), (136, 177, 89), (71, 108, 54))
VIOLET = ((237, 206, 250), (179, 111, 204), (100, 51, 136))
EMBER = ((255, 199, 138), (219, 102, 69), (124, 41, 36))
STONE = ((227, 216, 187), (158, 139, 114), (92, 77, 68))


class Mask:
    def __init__(self):
        self.image = Image.new("L", (DRAW_SIZE, DRAW_SIZE))
        self.draw = ImageDraw.Draw(self.image)

    def polygon(self, points, fill=255):
        self.draw.polygon([(round(x * UNIT), round(y * UNIT)) for x, y in points], fill)

    def ellipse(self, box, fill=255):
        self.draw.ellipse(tuple(round(x * UNIT) for x in box), fill)

    def box(self, box, radius=0, fill=255):
        self.draw.rounded_rectangle(tuple(round(x * UNIT) for x in box), round(radius * UNIT), fill)


def offset(mask, x, y):
    translated = Image.new("L", mask.size)
    translated.paste(mask, (round(x * UNIT), round(y * UNIT)))
    return translated


def shade(image, mask, palette=GOLD):
    hi, mid, low = palette
    paint = Image.new("RGBA", (1, DRAW_SIZE))
    for y in range(DRAW_SIZE):
        value = y / (DRAW_SIZE - 1)
        start, end, amount = (hi, mid, value * 2) if value < 0.5 else (mid, low, (value - 0.5) * 2)
        paint.putpixel((0, y), tuple(round(a + (b - a) * amount) for a, b in zip(start, end)) + (255,))
    shadow = Image.new("RGBA", image.size, (32, 20, 10, 0))
    shadow.putalpha(offset(mask, 0.8, 2).filter(ImageFilter.GaussianBlur(1.2 * UNIT)).point(lambda v: v * 3 // 4))
    image.alpha_composite(shadow)
    border = Image.new("RGBA", image.size, (83, 48, 21, 0))
    border.putalpha(mask)
    image.alpha_composite(border)
    inset = mask.filter(ImageFilter.MinFilter(7))
    body = paint.resize(image.size, Image.Resampling.NEAREST)
    body.putalpha(inset)
    image.alpha_composite(body)
    edge = ImageChops.subtract(inset, offset(inset, 0.9, 1.7))
    rim = Image.new("RGBA", image.size, (*hi, 0))
    rim.putalpha(edge.point(lambda v: v * 4 // 5))
    image.alpha_composite(rim)


def info(image):
    mark = Mask()
    mark.ellipse((13, 13, 87, 87))
    mark.ellipse((21, 21, 79, 79), 0)
    mark.ellipse((45, 31, 55, 41))
    mark.polygon([(41, 47), (54, 47), (54, 64), (60, 64), (60, 70), (40, 70), (40, 64), (45, 64), (45, 53), (41, 53)])
    shade(image, mark.image)


def rooms(image):
    mark = Mask()
    mark.polygon([(18, 22), (29, 22), (29, 30), (36, 30), (36, 22),
                  (46, 22), (46, 30), (54, 30), (54, 22), (64, 22), (64, 30),
                  (71, 30), (71, 22), (82, 22), (82, 40), (76, 46), (76, 75),
                  (82, 75), (82, 82), (18, 82), (18, 75), (24, 75), (24, 46), (18, 40)])
    mark.ellipse((36, 47, 64, 74), 0)
    mark.box((36, 60, 64, 82), fill=0)
    mark.box((25, 40, 75, 43), fill=0)
    shade(image, mark.image)


def spells(image):
    mark = Mask()
    mark.polygon([(50, 12), (60, 39), (86, 50), (60, 61), (50, 87), (40, 61), (14, 50), (40, 39)])
    mark.polygon([(50, 40), (59, 50), (50, 60), (41, 50)], 0)
    for x, y in ((72, 26), (27, 73)):
        mark.polygon([(x, y - 7), (x + 5, y), (x, y + 7), (x - 5, y)])
    shade(image, mark.image)


def workshop(image):
    anvil = Mask()
    anvil.polygon([(12, 60), (87, 60), (87, 63), (80, 69), (65, 71),
                   (60, 76), (61, 80), (70, 83), (70, 88), (30, 88), (30, 83),
                   (40, 79), (40, 75), (35, 71), (23, 69)])
    shade(image, anvil.image)
    hammer = Mask()
    hammer.polygon([(37, 32), (44, 28), (63, 51), (62, 55), (54, 55)])
    hammer.polygon([(30, 29), (35, 23), (48, 13), (57, 24),
                    (52, 30), (47, 31), (38, 39), (33, 39)])
    shade(image, hammer.image)


def potions(image):
    liquid = Mask()
    liquid.ellipse((27, 53, 73, 81))
    shade(image, liquid.image, GLASS)

    mark = Mask()
    mark.polygon([(41, 18), (59, 18), (62, 29), (38, 29)])
    mark.box((35, 29, 65, 36), 2)
    mark.box((38, 35, 62, 46))
    mark.ellipse((22, 41, 78, 85))
    mark.ellipse((30, 48, 70, 77), 0)
    mark.box((44, 36, 56, 52), fill=0)
    mark.ellipse((38, 60, 44, 66))
    mark.ellipse((48, 53, 52, 57))
    shade(image, mark.image)


def creatures(image):
    mark = Mask()
    mark.polygon([(15, 19), (25, 30), (35, 33), (42, 26), (58, 26), (65, 33),
                  (75, 30), (85, 19), (84, 35), (76, 45), (75, 62), (66, 74),
                  (59, 77), (55, 85), (45, 85), (41, 77), (34, 74), (25, 62),
                  (24, 45), (16, 35)])
    mark.polygon([(31, 44), (44, 49), (44, 55), (34, 53)], 0)
    mark.polygon([(69, 44), (56, 49), (56, 55), (66, 53)], 0)
    mark.polygon([(39, 65), (50, 68), (61, 65), (57, 73), (43, 73)], 0)
    shade(image, mark.image)


def altar(image):
    arch = Mask()
    arch.ellipse((18, 12, 82, 75))
    arch.ellipse((25, 19, 75, 68), 0)
    arch.box((14, 64, 85, 74), 2)
    arch.polygon([(23, 73), (77, 73), (86, 88), (14, 88)])
    arch.box((38, 79, 62, 82), fill=0)
    shade(image, arch.image)
    flame = Mask()
    flame.polygon([(52, 23), (57, 42), (65, 40), (67, 52), (62, 61),
                   (51, 66), (39, 61), (32, 52), (35, 43), (43, 49)])
    flame.polygon([(50, 45), (55, 54), (51, 60), (45, 56)], 0)
    shade(image, flame.image, VIOLET)


def fortify(image):
    shield = Mask()
    shield.polygon([(17, 21), (38, 18), (50, 12), (62, 18), (83, 21), (79, 59),
                    (68, 75), (50, 88), (32, 75), (21, 59)])
    shield.polygon([(26, 27), (42, 24), (50, 20), (58, 24), (74, 27), (70, 58),
                    (61, 69), (50, 78), (39, 69), (30, 58)], 0)
    shade(image, shield.image)
    brick = Mask()
    for x, y, w in ((35, 35, 29), (31, 46, 17), (51, 46, 17), (37, 57, 25)):
        brick.box((x, y, x + w, y + 8), 1)
    shade(image, brick.image, STONE)


def gear(mask, x, y, radius):
    points = []
    for tooth in range(32):
        angle = pi * tooth / 16
        distance = radius if tooth % 4 in (0, 1) else radius * .79
        points.append((x + cos(angle) * distance, y + sin(angle) * distance))
    mask.polygon(points)
    inner = radius * .39
    mask.ellipse((x - inner, y - inner, x + inner, y + inner), 0)


def assembly(image):
    wheel = Mask()
    gear(wheel, 70, 64, 22)
    shade(image, wheel.image, STONE)
    wheel = Mask()
    gear(wheel, 38, 38, 26)
    shade(image, wheel.image)


def construction(image):
    timber = Mask()
    timber.polygon([(15, 74), (32, 58), (85, 58), (85, 75), (67, 85), (15, 85)])
    timber.box((28, 74, 75, 78), fill=0)
    shade(image, timber.image, STONE)
    mallet = Mask()
    mallet.polygon([(39, 31), (47, 25), (69, 51), (62, 57)])
    mallet.polygon([(21, 25), (42, 11), (53, 24), (32, 40)])
    shade(image, mallet.image)


def avarice(image):
    coins = Mask()
    for x, y in ((12, 58), (12, 49), (53, 62), (53, 53), (53, 44), (53, 35)):
        coins.ellipse((x, y, x + 36, y + 24))
        coins.ellipse((x + 5, y + 5, x + 31, y + 15), 0)
    shade(image, coins.image)
    spark = Mask()
    spark.polygon([(30, 14), (36, 27), (47, 32), (36, 37), (30, 49), (24, 37), (13, 32), (24, 27)])
    shade(image, spark.image, VIOLET)


def prospector(image):
    pick = Mask()
    pick.polygon([(21, 76), (50, 39), (57, 45), (28, 84)])
    pick.polygon([(29, 23), (51, 27), (64, 35), (74, 55), (60, 49), (50, 39), (40, 33)])
    shade(image, pick.image)
    crystal = Mask()
    crystal.polygon([(63, 70), (73, 54), (81, 57), (86, 73), (78, 85), (63, 85), (57, 79)])
    crystal.polygon([(72, 65), (77, 62), (80, 73), (72, 79)], 0)
    shade(image, crystal.image, VIOLET)


def revelation(image):
    eye = Mask()
    eye.polygon([(11, 49), (24, 36), (38, 29), (50, 27), (62, 29), (76, 36),
                 (89, 49), (76, 63), (63, 69), (50, 72), (38, 69), (24, 63)])
    eye.polygon([(23, 49), (32, 41), (42, 36), (58, 36), (68, 41), (77, 49),
                 (68, 58), (58, 63), (42, 63), (32, 58)], 0)
    for x, y in ((50, 17), (50, 82)):
        eye.polygon([(x, y - 7), (x + 5, y), (x, y + 7), (x - 5, y)])
    shade(image, eye.image)
    pupil = Mask()
    pupil.ellipse((38, 36, 62, 63))
    pupil.polygon([(50, 41), (54, 49), (50, 58), (46, 49)], 0)
    shade(image, pupil.image, VIOLET)


def overload(image):
    halo = Mask()
    halo.ellipse((18, 18, 82, 82))
    halo.ellipse((26, 26, 74, 74), 0)
    shade(image, halo.image, VIOLET)
    bolt = Mask()
    bolt.polygon([(56, 11), (36, 50), (49, 52), (40, 89), (70, 44), (55, 42), (66, 11)])
    shade(image, bolt.image)


def besiege(image):
    beam = Mask()
    beam.polygon([(16, 58), (25, 67), (66, 42), (61, 32)])
    beam.polygon([(25, 47), (33, 44), (42, 64), (34, 68)])
    shade(image, beam.image)
    head = Mask()
    head.polygon([(55, 26), (72, 17), (87, 30), (88, 44), (73, 57), (62, 55), (54, 44)])
    head.ellipse((62, 28, 72, 38), 0)
    head.polygon([(76, 32), (85, 36), (76, 41)], 0)
    shade(image, head.image, STONE)


def uprising(image):
    ground = Mask()
    ground.polygon([(13, 81), (23, 70), (34, 74), (47, 66), (64, 75), (77, 70), (89, 82), (88, 90), (13, 90)])
    ground.polygon([(56, 76), (60, 83), (76, 86), (56, 86), (48, 78)], 0)
    shade(image, ground.image, VIOLET)
    bones = Mask()
    bones.polygon([(41, 77), (40, 64), (26, 48), (25, 39), (32, 37), (41, 47), (40, 23),
                   (44, 17), (49, 19), (53, 43), (56, 12), (63, 13), (65, 44), (71, 27),
                   (77, 31), (76, 52), (64, 66), (62, 77)])
    bones.box((52, 51, 62, 55), 2, fill=0)
    shade(image, bones.image, STONE)


def sacrifice(image):
    bowl = Mask()
    bowl.polygon([(17, 62), (83, 62), (74, 74), (61, 79), (61, 84), (73, 87),
                  (73, 91), (27, 91), (27, 87), (39, 84), (39, 79), (26, 74)])
    shade(image, bowl.image)
    blade = Mask()
    blade.polygon([(63, 10), (69, 16), (59, 26), (66, 33), (61, 38), (55, 35),
                    (32, 57), (42, 28), (38, 23), (43, 18), (51, 22)])
    shade(image, blade.image, STONE)
    drop = Mask()
    drop.polygon([(65, 42), (72, 53), (68, 58), (61, 58), (58, 53)])
    shade(image, drop.image, EMBER)


def vampire(image):
    wings = Mask()
    wings.polygon([(10, 29), (22, 20), (33, 24), (44, 42), (50, 24), (56, 42),
                   (67, 24), (78, 20), (90, 29), (83, 65), (72, 56), (61, 60),
                   (50, 77), (39, 60), (28, 56), (17, 65)])
    shade(image, wings.image, EMBER)
    fang = Mask()
    fang.polygon([(35, 53), (46, 55), (40, 75)])
    fang.polygon([(65, 53), (54, 55), (60, 75)])
    shade(image, fang.image, STONE)


def armageddon(image):
    rays = Mask()
    rays.polygon([(22, 14), (51, 27), (42, 10), (68, 30), (76, 23), (84, 54), (64, 71), (39, 67)])
    rays.polygon([(13, 61), (33, 72), (44, 86), (18, 80)])
    shade(image, rays.image, EMBER)
    meteor = Mask()
    meteor.polygon([(49, 46), (69, 40), (84, 49), (86, 63), (71, 81),
                    (52, 82), (39, 70), (42, 56)])
    meteor.polygon([(62, 47), (63, 59), (54, 70), (65, 67), (71, 61), (77, 59), (72, 53)], 0)
    shade(image, meteor.image)


def write_atlas(path, artwork):
    atlas = Image.new("RGBA", (len(artwork) * SIZE, SIZE))
    for index, draw in enumerate(artwork):
        image = Image.new("RGBA", (DRAW_SIZE, DRAW_SIZE))
        draw(image)
        atlas.paste(image.resize((SIZE, SIZE), Image.Resampling.LANCZOS), (index * SIZE, 0))
    atlas.save(path, optimize=True)


def main():
    data = Path(__file__).resolve().parent.parent / "config/fxdata"
    write_atlas(data / "sidebar-tabs.png", (info, rooms, spells, workshop, potions, creatures, altar))
    # Keep the recipe atlas in enum NexusRitual order.
    write_atlas(data / "sidebar-rituals.png", (fortify, assembly, construction, avarice, prospector,
        revelation, overload, besiege, uprising, sacrifice, vampire, armageddon))


if __name__ == "__main__":
    main()
