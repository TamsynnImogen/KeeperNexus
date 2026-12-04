#!/usr/bin/env python3
"""Draw the original coloured trap and door emblems for the Keeper Nexus sidebar."""

from functools import partial
from pathlib import Path

from PIL import Image

from generate_sidebar_icons import DRAW_SIZE, GOLD, SIZE, Mask, shade
from generate_room_icons import BLUE, BRONZE, FIRE, GREEN, IVORY, RED, TEAL, VIOLET, WOOD, layer

# Warm greys. The cool room greys fall onto violet entries of the game palette.
STONE = ((214, 204, 178), (150, 140, 116), (88, 78, 60))
STEEL = ((226, 224, 214), (160, 156, 146), (92, 86, 78))


def arch(left, top, right, bottom):
    """Points of a door with a round arched head."""
    mid, rise = (left + right) / 2, (right - left) / 2
    points = [(left, bottom), (left, top + rise)]
    for step in range(1, 12):
        import math
        angle = math.pi - math.pi * step / 12
        points.append((mid + rise * math.cos(angle), top + rise - rise * math.sin(angle)))
    points += [(right, top + rise), (right, bottom)]
    return points


def wood(image):
    layer(image, STONE, polygons=(arch(16, 12, 84, 88),))
    layer(image, WOOD, polygons=(arch(23, 19, 77, 86),))
    layer(image, WOOD, boxes=(((36, 24, 40, 84), 1), ((49, 19, 51, 86), 1), ((60, 24, 64, 84), 1)))
    ring = Mask()
    ring.ellipse((60, 50, 74, 64))
    ring.ellipse((63, 53, 71, 61), 0)
    shade(image, ring.image, STEEL)


def braced(image):
    layer(image, STONE, polygons=(arch(16, 12, 84, 88),))
    layer(image, WOOD, polygons=(arch(23, 19, 77, 86),))
    layer(image, BRONZE, boxes=(((22, 36, 78, 43), 2), ((22, 66, 78, 73), 2)),
          polygons=([(26, 70), (32, 70), (74, 40), (68, 40)],))
    layer(image, GOLD, ellipses=((63, 51, 71, 59),))


def steel(image):
    layer(image, STONE, polygons=(arch(16, 12, 84, 88),))
    layer(image, STEEL, polygons=(arch(23, 19, 77, 86),))
    layer(image, STEEL, boxes=(((29, 44, 71, 50), 2), ((29, 64, 71, 70), 2)))
    layer(image, IVORY, ellipses=tuple((x - 3, y - 3, x + 3, y + 3)
                                       for x in (31, 50, 69) for y in (33, 57, 79)))


def magic(image):
    layer(image, STONE, polygons=(arch(16, 12, 84, 88),))
    layer(image, VIOLET, polygons=(arch(23, 19, 77, 86),))
    layer(image, BLUE, ellipses=((33, 38, 67, 72),))
    layer(image, IVORY, polygons=([(50, 41), (54, 52), (65, 55), (54, 58), (50, 69),
                                    (46, 58), (35, 55), (46, 52)],))


def secret(image):
    rows = []
    for row, top in enumerate(range(14, 86, 14)):
        shift = 0 if row % 2 == 0 else 12
        for left in range(10 - shift, 90, 24):
            rows.append(((max(left, 10), top, min(left + 22, 90), top + 12), 2))
    layer(image, STONE, boxes=tuple(rows))
    layer(image, GOLD, polygons=([(46, 46), (54, 46), (52, 56), (57, 72), (43, 72), (48, 56)],),
          ellipses=((43, 38, 57, 52),))


def midas(image):
    layer(image, BRONZE, polygons=(arch(16, 12, 84, 88),))
    layer(image, GOLD, polygons=(arch(23, 19, 77, 86),))
    layer(image, BRONZE, ellipses=((34, 40, 66, 72),))
    layer(image, GOLD, ellipses=((38, 44, 62, 68),))
    layer(image, BRONZE, boxes=(((47, 48, 53, 64), 2),))


def boulder(image):
    layer(image, BRONZE, boxes=(((10, 79, 90, 87), 3),))
    layer(image, IVORY, boxes=(((8, 34, 26, 39), 2), ((12, 46, 24, 51), 2), ((8, 58, 22, 63), 2)))
    layer(image, STONE, ellipses=((28, 18, 90, 80),))
    layer(image, STONE, polygons=([(44, 32), (60, 28), (66, 40), (54, 46)], [(62, 56), (78, 52), (76, 66), (66, 68)]))


def alarm(image):
    layer(image, WOOD, boxes=(((44, 10, 56, 22), 3),))
    layer(image, GOLD, polygons=([(50, 16), (66, 24), (72, 44), (74, 64), (84, 74), (16, 74), (26, 64),
                                   (28, 44), (34, 24)],))
    layer(image, BRONZE, ellipses=((42, 70, 58, 86),))
    layer(image, IVORY, polygons=([(8, 30), (16, 26), (18, 32)], [(92, 30), (84, 26), (82, 32)],
                                   [(6, 46), (14, 46), (13, 51)], [(94, 46), (86, 46), (87, 51)]))


def poison_gas(image):
    layer(image, STEEL, boxes=(((22, 72, 78, 86), 3),))
    layer(image, STEEL, boxes=(((28, 76, 34, 82), 1), ((40, 76, 46, 82), 1), ((54, 76, 60, 82), 1),
                               ((66, 76, 72, 82), 1)))
    layer(image, GREEN, ellipses=((18, 38, 50, 68), (38, 22, 72, 56), (56, 40, 86, 68), (30, 50, 70, 74)))
    layer(image, TEAL, ellipses=((40, 40, 50, 50), (56, 46, 66, 56)))


def lightning(image):
    layer(image, STEEL, ellipses=((14, 14, 86, 86),))
    layer(image, BLUE, ellipses=((21, 21, 79, 79),))
    layer(image, IVORY, polygons=([(56, 16), (34, 52), (48, 52), (40, 84), (68, 42), (53, 42), (62, 16)],))


def word_of_power(image):
    layer(image, VIOLET, ellipses=((10, 10, 90, 90),))
    layer(image, BLUE, ellipses=((20, 20, 80, 80),))
    layer(image, VIOLET, ellipses=((28, 28, 72, 72),))
    layer(image, IVORY, polygons=([(50, 14), (55, 26), (45, 26)], [(50, 86), (45, 74), (55, 74)],
                                   [(14, 50), (26, 45), (26, 55)], [(86, 50), (74, 55), (74, 45)],
                                   [(50, 34), (62, 50), (50, 66), (38, 50)]))


def lava(image):
    layer(image, STONE, polygons=([(8, 56), (22, 46), (40, 50), (60, 44), (80, 48), (92, 58), (84, 82),
                                    (60, 88), (36, 88), (14, 80)],))
    layer(image, FIRE, polygons=([(18, 60), (32, 54), (50, 58), (68, 52), (82, 60), (76, 76), (54, 82),
                                   (32, 80), (20, 72)],))
    layer(image, RED, ellipses=((36, 62, 48, 72), (58, 62, 68, 70)))
    layer(image, FIRE, polygons=([(46, 50), (50, 14), (56, 32), (62, 22), (60, 50)],))


def tnt(image):
    layer(image, RED, boxes=(((20, 40, 36, 86), 4), ((42, 34, 58, 86), 4), ((64, 40, 80, 86), 4)))
    layer(image, BRONZE, boxes=(((16, 56, 84, 64), 2),))
    layer(image, WOOD, polygons=([(49, 34), (53, 34), (60, 18), (56, 16)],))
    layer(image, FIRE, polygons=([(58, 4), (63, 14), (74, 12), (66, 20), (70, 30), (60, 24), (52, 30),
                                   (55, 20), (46, 14), (56, 13)],))


def sentry(image):
    layer(image, STONE, polygons=([(22, 86), (30, 62), (70, 62), (78, 86)],))
    layer(image, STEEL, ellipses=((26, 30, 74, 72),))
    layer(image, STEEL, boxes=(((60, 42, 92, 54), 3),))
    layer(image, RED, ellipses=((38, 42, 52, 56),))
    layer(image, IVORY, ellipses=((42, 44, 47, 49),))


def ballista(image):
    layer(image, WOOD, polygons=([(10, 30), (50, 46), (90, 30), (92, 38), (50, 56), (8, 38)],),
          boxes=(((44, 40, 56, 88), 3),))
    layer(image, IVORY, polygons=([(12, 36), (50, 66), (88, 36), (88, 40), (50, 70), (12, 40)],))
    layer(image, STEEL, boxes=(((48, 18, 52, 74), 1),),
          polygons=([(50, 6), (58, 20), (42, 20)],))
    layer(image, RED, polygons=([(44, 70), (50, 64), (56, 70), (56, 78), (44, 78)],))


def bombard(image):
    layer(image, WOOD, boxes=(((14, 67, 85, 79), 4),))
    layer(image, BRONZE, polygons=([(31, 57), (55, 53), (75, 75), (35, 77)],))
    layer(image, STEEL, polygons=([(21, 49), (78, 20), (88, 35), (33, 64)],))
    layer(image, STONE, polygons=([(76, 18), (88, 19), (93, 27), (89, 38), (83, 40), (74, 32)],))
    layer(image, RED, ellipses=((79, 23, 88, 34),))
    layer(image, GOLD, ellipses=((22, 68, 46, 90), (58, 68, 82, 90)))
    layer(image, WOOD, ellipses=((30, 76, 38, 83), (66, 76, 74, 83)))


def blade_lotus(image):
    layer(image, VIOLET, ellipses=((22, 25, 78, 84),))
    layer(image, STEEL, polygons=([(50, 10), (58, 29), (55, 50), (45, 50), (42, 29)],
                                   [(89, 35), (79, 53), (60, 59), (55, 50), (71, 39)],
                                   [(77, 83), (58, 74), (52, 60), (59, 55), (73, 65)],
                                   [(23, 83), (27, 65), (41, 55), (48, 60), (42, 74)],
                                   [(11, 35), (29, 39), (45, 50), (40, 59), (21, 53)]))
    layer(image, BRONZE, ellipses=((36, 39, 64, 66),))
    layer(image, RED, ellipses=((42, 45, 58, 60),))


def alchemine(image):
    layer(image, STONE, ellipses=((8, 46, 92, 87),))
    layer(image, BRONZE, ellipses=((14, 38, 86, 78),))
    layer(image, STEEL, ellipses=((29, 34, 71, 69),))
    layer(image, GREEN, ellipses=((35, 39, 65, 64),))
    layer(image, IVORY, ellipses=((42, 43, 50, 51), (54, 50, 61, 57)))
    layer(image, RED, ellipses=((18, 54, 27, 62), (73, 54, 82, 62)))


def rampart(image):
    layer(image, STONE, polygons=([(11, 20), (24, 20), (24, 32), (37, 32), (37, 20), (50, 20),
                                    (50, 32), (64, 32), (64, 20), (78, 20), (89, 31), (84, 81), (17, 81)],))
    layer(image, STEEL, boxes=(((11, 54, 89, 61), 2), ((15, 75, 86, 83), 2)))
    layer(image, WOOD, boxes=(((24, 40, 31, 53), 1), ((47, 40, 54, 53), 1), ((70, 40, 77, 53), 1)))


def augrum_wall(image):
    layer(image, GOLD, polygons=([(13, 31), (50, 12), (87, 31), (87, 71), (50, 90), (13, 71)],))
    layer(image, BRONZE, polygons=([(50, 47), (87, 31), (87, 71), (50, 90)],))
    layer(image, IVORY, polygons=([(50, 20), (71, 31), (50, 42), (29, 31)],))
    layer(image, WOOD, boxes=(((28, 54, 35, 73), 1), ((63, 54, 70, 73), 1)))


def well_of_souls(image):
    layer(image, STONE, ellipses=((12, 47, 88, 87),))
    layer(image, STEEL, ellipses=((12, 39, 88, 76),))
    layer(image, TEAL, ellipses=((25, 44, 75, 65),))
    layer(image, VIOLET, polygons=([(38, 56), (36, 37), (46, 26), (56, 22), (64, 11),
                                    (69, 25), (65, 42), (51, 53)],))
    layer(image, IVORY, ellipses=((49, 34, 54, 41), (57, 30, 62, 38)))


def sentinel(image):
    layer(image, STONE, boxes=(((25, 76, 75, 88), 3),))
    layer(image, STEEL, polygons=([(18, 39), (36, 28), (64, 28), (82, 39), (74, 70), (59, 77), (41, 77), (26, 70)],))
    layer(image, VIOLET, polygons=([(35, 23), (50, 11), (65, 23), (66, 47), (50, 59), (34, 47)],))
    layer(image, GOLD, boxes=(((40, 31, 60, 38), 2),))
    layer(image, IVORY, polygons=([(49, 55), (57, 65), (49, 75), (41, 65)],))


def portcullis(image):
    layer(image, STONE, polygons=(arch(10, 13, 90, 86),))
    layer(image, WOOD, polygons=(arch(22, 23, 78, 87),))
    layer(image, STEEL, polygons=tuple([(x, 24), (x + 6, 24), (x + 6, 74), (x + 3, 89), (x, 74)]
                                      for x in (24, 39, 54, 69)),
          boxes=(((23, 39, 77, 46), 1), ((23, 59, 77, 66), 1)))
    layer(image, BRONZE, ellipses=((46, 56, 55, 65),))


def glacial(image):
    layer(image, STONE, polygons=(arch(13, 13, 87, 87),))
    layer(image, BLUE, polygons=(arch(24, 22, 76, 85),))
    layer(image, TEAL, polygons=([(43, 29), (58, 22), (72, 47), (65, 74), (42, 87), (30, 68), (34, 47)],))
    layer(image, IVORY, polygons=([(50, 32), (60, 48), (52, 76), (42, 57)],))


def bottle(image, liquid, mark):
    layer(image, WOOD, boxes=(((40, 11, 60, 25), 3),))
    layer(image, STEEL, polygons=([(36, 21), (64, 21), (64, 41), (79, 54), (82, 72),
                                    (74, 85), (62, 90), (37, 90), (24, 84), (18, 71), (21, 54), (36, 41)],))
    layer(image, liquid, polygons=([(23, 61), (43, 55), (59, 61), (76, 55), (78, 71), (71, 82),
                                     (61, 86), (38, 86), (27, 81), (22, 71)],))
    layer(image, IVORY, polygons=(mark,), boxes=(((35, 27, 41, 46), 3),))
    layer(image, BRONZE, boxes=(((36, 21, 64, 29), 2),))


# Engraved marks stay distinguishable when the different liquids are dimmed.
POTION_ART = (
    ("POTION_HASTE", FIRE, [(35, 65), (57, 65), (57, 58), (67, 71), (57, 82), (57, 76), (35, 76)]),
    ("POTION_HELLFIRE", RED, [(51, 59), (55, 69), (63, 66), (62, 77), (54, 82), (44, 80), (38, 73), (45, 71)]),
    ("POTION_FREEZE", BLUE, [(51, 58), (56, 67), (66, 72), (56, 76), (51, 85), (46, 76), (36, 72), (46, 67)]),
    ("POTION_WORK_A_LOT", GOLD, [(35, 65), (56, 59), (66, 64), (54, 68), (49, 82), (42, 80), (48, 67)]),
    ("POTION_WISDOM_JUICE", VIOLET, [(34, 62), (45, 64), (51, 67), (57, 64), (68, 62), (68, 77),
                                   (57, 78), (51, 82), (45, 78), (34, 77)]),
    ("POTION_TRANSMUTATION", GREEN, [(39, 65), (61, 65), (66, 79), (34, 79)]),
    ("POTION_SPIRIT_WORKERS", TEAL, [(42, 63), (57, 59), (64, 69), (60, 78), (51, 84), (54, 76), (39, 75)]),
    ("POTION_FROST_WEAVER", TEAL, [(36, 63), (64, 63), (57, 69), (64, 80), (36, 80), (43, 72)]),
    ("POTION_THUNDERLING", BLUE, [(54, 59), (43, 73), (51, 73), (47, 85), (63, 69), (54, 69), (60, 59)]),
    ("POTION_REANIMATION", GREEN, [(47, 60), (55, 60), (55, 67), (63, 67), (63, 75), (55, 75), (55, 82),
                                  (47, 82), (47, 75), (39, 75), (39, 67), (47, 67)]),
    ("POTION_WORMHOLE", VIOLET, [(39, 66), (49, 60), (61, 64), (66, 72), (61, 80), (52, 83),
                               (45, 77), (46, 70), (53, 68), (56, 72), (51, 75), (55, 77), (61, 73), (57, 67)]),
)


# Keep the atlas order in sync with craft_codes in sidebar_tab_icons.c.
ARTWORK = (
    ("WOOD", wood), ("BRACED", braced), ("STEEL", steel), ("MAGIC", magic), ("SECRET", secret), ("MIDAS", midas),
    ("BOULDER", boulder), ("ALARM", alarm), ("POISON_GAS", poison_gas), ("LIGHTNING", lightning),
    ("WORD_OF_POWER", word_of_power), ("LAVA", lava), ("TNT", tnt), ("SENTRY", sentry), ("BALLISTA", ballista),
    ("BOMBARD", bombard), ("BLADE_LOTUS", blade_lotus), ("ALCHEMINE", alchemine), ("RAMPART", rampart),
    ("AUGRUM_WALL", augrum_wall), ("WELL_OF_SOULS", well_of_souls), ("SENTINEL", sentinel),
    ("PORTCULLIS", portcullis), ("GLACIAL", glacial),
    *((code, partial(bottle, liquid=liquid, mark=mark)) for code, liquid, mark in POTION_ART),
)


def main():
    atlas = Image.new("RGBA", (len(ARTWORK) * SIZE, SIZE))
    for index, (_, draw) in enumerate(ARTWORK):
        image = Image.new("RGBA", (DRAW_SIZE, DRAW_SIZE))
        draw(image)
        atlas.paste(image.resize((SIZE, SIZE), Image.Resampling.LANCZOS), (index * SIZE, 0))
    root = Path(__file__).resolve().parent.parent
    atlas.save(root / "config/fxdata/sidebar-craft.png", optimize=True)


if __name__ == "__main__":
    main()
