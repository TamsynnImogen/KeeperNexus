#!/usr/bin/env python3
"""Draw the original coloured spell emblems for the Keeper Nexus Magic tab."""

import math
from pathlib import Path

from PIL import Image

from generate_sidebar_icons import DRAW_SIZE, GOLD, SIZE, Mask, shade
from generate_room_icons import BLUE, BRONZE, FIRE, GREEN, IVORY, RED, TEAL, VIOLET, WOOD, layer
from generate_craft_icons import STEEL, STONE

ICE = ((236, 248, 246), (150, 214, 220), (66, 128, 146))


def star(cx, cy, outer, inner, points=5, turn=-90):
    result = []
    for i in range(points * 2):
        radius = outer if i % 2 == 0 else inner
        angle = math.radians(turn + i * 180 / points)
        result.append((cx + radius * math.cos(angle), cy + radius * math.sin(angle)))
    return result


def ring(palette, image, outer, inner):
    mask = Mask()
    mask.ellipse(outer)
    mask.ellipse(inner, 0)
    shade(image, mask.image, palette)


def possess(image):
    layer(image, VIOLET, polygons=([(8, 50), (28, 28), (50, 22), (72, 28), (92, 50), (72, 72), (50, 78), (28, 72)],))
    layer(image, IVORY, polygons=([(18, 50), (34, 34), (50, 30), (66, 34), (82, 50), (66, 66), (50, 70), (34, 66)],))
    layer(image, VIOLET, ellipses=((34, 34, 66, 66),))
    layer(image, RED, ellipses=((44, 40, 56, 60),))


def imp(image):
    layer(image, BRONZE, polygons=([(22, 40), (12, 12), (36, 32)], [(78, 40), (88, 12), (64, 32)]))
    layer(image, RED, ellipses=((22, 26, 78, 84),))
    layer(image, GOLD, polygons=([(32, 46), (46, 50), (32, 56)], [(68, 46), (54, 50), (68, 56)]))
    layer(image, IVORY, polygons=([(36, 68), (64, 68), (58, 74), (50, 70), (42, 74)],))


def sight(image):
    layer(image, BRONZE, polygons=([(30, 86), (36, 70), (64, 70), (70, 86)],))
    layer(image, TEAL, ellipses=((22, 12, 78, 68),))
    layer(image, IVORY, ellipses=((34, 22, 48, 36),))


def speed(image):
    for left in (12, 36, 60):
        layer(image, GOLD, polygons=([(left, 20), (left + 14, 20), (left + 32, 50), (left + 14, 80), (left, 80),
                                       (left + 18, 50)],))


def obey(image):
    for box in ((10, 34, 44, 66), (33, 34, 67, 66), (56, 34, 90, 66)):
        ring(STEEL, image, box, (box[0] + 8, box[1] + 8, box[2] - 8, box[3] - 8))


def conceal(image):
    shadow = ((96, 82, 104), (52, 42, 62), (24, 18, 30))
    layer(image, VIOLET, polygons=([(50, 6), (70, 14), (82, 36), (86, 90), (14, 90), (18, 36), (30, 14)],))
    layer(image, shadow, ellipses=((28, 26, 72, 76),))
    layer(image, GOLD, polygons=([(34, 48), (46, 46), (44, 52)], [(66, 48), (54, 46), (56, 52)]))


def hold_audience(image):
    layer(image, BRONZE, polygons=([(12, 58), (52, 40), (80, 20), (90, 26), (86, 76), (78, 80), (52, 62), (12, 66)],))
    layer(image, GOLD, ellipses=((76, 22, 92, 80),))
    layer(image, IVORY, polygons=([(8, 56), (14, 52), (14, 72), (8, 68)],))


def call_to_arms(image):
    layer(image, WOOD, boxes=(((20, 8, 28, 92), 2),))
    layer(image, RED, polygons=([(28, 14), (84, 14), (70, 34), (84, 54), (28, 54)],))
    layer(image, GOLD, polygons=(star(52, 34, 11, 5),))


def cave_in(image):
    layer(image, STONE, polygons=([(6, 82), (26, 74), (50, 80), (74, 72), (94, 82), (94, 92), (6, 92)],))
    layer(image, STONE, polygons=([(18, 20), (36, 14), (42, 32), (24, 40)], [(52, 6), (72, 10), (70, 30), (50, 28)],
                                   [(40, 44), (60, 40), (64, 62), (42, 64)], [(70, 36), (88, 42), (82, 58), (68, 54)]))
    layer(image, IVORY, boxes=(((28, 44, 32, 58), 1), ((76, 64, 80, 70), 1), ((60, 30, 63, 36), 1)))


def heal(image):
    layer(image, RED, polygons=([(50, 88), (12, 50), (12, 28), (28, 14), (50, 26), (72, 14), (88, 28), (88, 50)],))
    layer(image, IVORY, boxes=(((44, 28, 56, 70), 2), ((29, 43, 71, 55), 2)))


def lightning(image):
    layer(image, STONE, ellipses=((14, 8, 50, 38), (36, 4, 76, 38), (60, 12, 90, 40)))
    layer(image, GOLD, polygons=([(54, 32), (36, 62), (50, 62), (40, 94), (70, 52), (56, 52), (66, 32)],))


def protect(image):
    layer(image, STEEL, polygons=([(50, 8), (86, 20), (82, 58), (50, 92), (18, 58), (14, 20)],))
    layer(image, BLUE, polygons=([(50, 18), (76, 27), (73, 56), (50, 81), (27, 56), (24, 27)],))
    layer(image, GOLD, polygons=(star(50, 48, 18, 8),))


def chicken(image):
    layer(image, IVORY, ellipses=((24, 14, 76, 88),))
    layer(image, BRONZE, polygons=([(26, 50), (36, 44), (44, 54), (54, 42), (64, 52), (74, 46), (74, 52), (64, 58),
                                    (54, 48), (44, 60), (36, 50), (26, 56)],))


def disease(image):
    layer(image, GREEN, polygons=([(50, 6), (74, 46), (78, 64), (66, 84), (50, 90), (34, 84), (22, 64), (26, 46)],))
    layer(image, TEAL, ellipses=((36, 52, 48, 64), (54, 62, 64, 72), (52, 38, 60, 46)))


def destroy_walls(image):
    rows = []
    for row, top in enumerate(range(16, 84, 17)):
        shift = 0 if row % 2 == 0 else 13
        for left in range(10 - shift, 90, 26):
            rows.append(((max(left, 10), top, min(left + 24, 90), top + 15), 2))
    layer(image, STONE, boxes=tuple(rows))
    layer(image, FIRE, polygons=(star(50, 50, 30, 12, points=8, turn=-90),))


def tunneller(image):
    layer(image, WOOD, polygons=([(20, 86), (28, 92), (66, 40), (58, 34)],))
    layer(image, STEEL, polygons=([(18, 32), (40, 14), (62, 12), (88, 24), (66, 28), (82, 52), (62, 34), (42, 30)],))


def vision(image):
    for i in range(12):
        angle = math.radians(i * 30)
        x, y = 50 + 40 * math.cos(angle), 50 + 40 * math.sin(angle)
        layer(image, GOLD, polygons=([(50 + 26 * math.cos(angle - 0.12), 50 + 26 * math.sin(angle - 0.12)),
                                       (x, y), (50 + 26 * math.cos(angle + 0.12), 50 + 26 * math.sin(angle + 0.12))],))
    layer(image, IVORY, polygons=([(20, 50), (35, 37), (50, 33), (65, 37), (80, 50), (65, 63), (50, 67), (35, 63)],))
    layer(image, TEAL, ellipses=((40, 40, 60, 60),))


def slow(image):
    layer(image, WOOD, boxes=(((22, 8, 78, 16), 3), ((22, 84, 78, 92), 3)))
    layer(image, ICE, polygons=([(28, 16), (72, 16), (54, 50), (72, 84), (28, 84), (46, 50)],))
    layer(image, GOLD, polygons=([(36, 24), (64, 24), (52, 44), (48, 44)], [(50, 60), (66, 82), (34, 82)]))


def flight(image):
    for side in (-1, 1):
        for i, (length, drop) in enumerate(((42, 18), (36, 32), (28, 46))):
            root_y = 40 + i * 9
            tip = (50 + side * length, drop)
            layer(image, IVORY, polygons=([(50 + side * 6, root_y), (50 + side * (length - 10), drop - 4), tip,
                                            (50 + side * (length - 6), drop + 10), (50 + side * 6, root_y + 10)],))
    layer(image, BRONZE, ellipses=((42, 40, 58, 76),))


def time_bomb(image):
    layer(image, STONE, ellipses=((16, 26, 80, 90),))
    layer(image, BRONZE, boxes=(((40, 18, 56, 30), 3),))
    layer(image, FIRE, polygons=(star(58, 12, 10, 4),))
    layer(image, IVORY, ellipses=((30, 40, 66, 76),))
    layer(image, BRONZE, boxes=(((46, 46, 50, 60), 1), ((46, 56, 58, 60), 1)))


def rebound(image):
    layer(image, STEEL, polygons=([(62, 10), (88, 20), (86, 60), (62, 90)],))
    layer(image, BLUE, polygons=([(66, 20), (82, 26), (80, 58), (66, 76)],))
    layer(image, GOLD, polygons=([(10, 74), (52, 50), (14, 26), (20, 22), (60, 46), (60, 54), (16, 80)],))


def freeze(image):
    for i in range(3):
        angle = math.radians(i * 60)
        dx, dy = math.cos(angle), math.sin(angle)
        nx, ny = -dy * 4, dx * 4
        layer(image, ICE, polygons=([(50 - 40 * dx + nx, 50 - 40 * dy + ny), (50 + 40 * dx + nx, 50 + 40 * dy + ny),
                                      (50 + 40 * dx - nx, 50 + 40 * dy - ny), (50 - 40 * dx - nx, 50 - 40 * dy - ny)],))
    layer(image, ICE, polygons=(star(50, 50, 16, 8, points=6),))


def armageddon(image):
    layer(image, RED, polygons=(star(50, 50, 44, 26, points=12),))
    layer(image, FIRE, ellipses=((24, 24, 76, 76),))
    layer(image, GOLD, ellipses=((36, 36, 64, 64),))


def annex(image):
    layer(image, STONE, polygons=([(10, 68), (49, 46), (90, 67), (49, 89)],))
    layer(image, BRONZE, boxes=(((33, 14, 40, 70), 2),))
    layer(image, TEAL, polygons=([(40, 15), (85, 20), (72, 34), (85, 48), (40, 43)],))
    layer(image, IVORY, polygons=(star(58, 30, 11, 5),))


def unclaim(image):
    layer(image, STONE, polygons=([(10, 68), (47, 46), (89, 68), (51, 89)],))
    layer(image, WOOD, polygons=([(26, 16), (33, 12), (64, 71), (57, 75)],))
    layer(image, RED, polygons=([(35, 19), (72, 15), (86, 40), (50, 45)],))
    layer(image, IVORY, polygons=([(17, 50), (36, 50), (36, 45), (45, 54), (36, 63), (36, 58), (17, 58)],))


def volcanic_bridge(image):
    layer(image, FIRE, polygons=([(7, 65), (25, 58), (47, 65), (65, 56), (93, 67), (86, 81), (12, 81)],))
    layer(image, STONE, polygons=([(7, 58), (28, 33), (50, 24), (73, 33), (94, 58),
                                    (89, 68), (67, 47), (50, 41), (33, 47), (12, 68)],))
    layer(image, BRONZE, polygons=([(45, 27), (56, 27), (55, 41), (45, 41)],))


def worker_rally(image):
    layer(image, WOOD, polygons=([(20, 78), (24, 86), (59, 48), (54, 42)],))
    layer(image, STEEL, polygons=([(26, 43), (44, 28), (58, 22), (78, 25), (91, 40), (70, 35), (52, 34)],))
    layer(image, GOLD, polygons=([(50, 72), (63, 72), (63, 61), (78, 76), (63, 91), (63, 80), (50, 80)],))
    layer(image, IVORY, polygons=(star(28, 24, 11, 5),))


def impasse(image):
    layer(image, STONE, boxes=(((12, 76, 88, 88), 4), ((19, 18, 31, 78), 2), ((69, 18, 81, 78), 2)))
    layer(image, RED, boxes=(((14, 28, 86, 68), 8),))
    layer(image, IVORY, boxes=(((27, 44, 73, 52), 2),))


def recall(image):
    layer(image, BLUE, polygons=([(36, 17), (51, 8), (75, 18), (91, 37), (92, 59), (77, 77),
                                   (55, 88), (32, 79), (24, 65), (36, 62), (45, 74), (56, 76),
                                   (72, 68), (80, 55), (78, 41), (66, 28), (52, 24), (48, 37),
                                   (17, 25), (41, 7)],))
    layer(image, GOLD, polygons=(star(57, 49, 16, 7, points=4),))


def forge(image):
    layer(image, STEEL, polygons=([(9, 46), (92, 46), (76, 61), (62, 62), (61, 74),
                                    (76, 79), (76, 89), (25, 89), (25, 79), (40, 74), (40, 62), (26, 59)],))
    layer(image, FIRE, polygons=(star(51, 27, 20, 7, points=7),))


def shackle(image):
    ring(STEEL, image, (10, 16, 56, 62), (20, 26, 46, 52))
    ring(STEEL, image, (45, 42, 91, 88), (55, 52, 81, 78))
    layer(image, BRONZE, boxes=(((42, 48, 59, 61), 3),))
    layer(image, VIOLET, polygons=(star(76, 26, 15, 6, points=4),))


def enrage(image):
    layer(image, FIRE, polygons=([(15, 60), (20, 34), (37, 46), (48, 10), (64, 40), (80, 22),
                                   (78, 43), (88, 63), (81, 83), (63, 91), (37, 91), (20, 83)],))
    layer(image, RED, ellipses=((29, 45, 75, 84),))
    layer(image, IVORY, polygons=([(34, 56), (47, 61), (42, 65)], [(68, 56), (55, 61), (60, 65)]))
    layer(image, IVORY, boxes=(((42, 73, 60, 78), 2),))


def shockwave(image):
    ring(BRONZE, image, (6, 32, 94, 82), (15, 39, 85, 74))
    ring(FIRE, image, (22, 43, 78, 73), (30, 49, 70, 66))
    layer(image, IVORY, polygons=(star(50, 53, 24, 8, points=6),))


def magical_meat(image):
    layer(image, IVORY, polygons=([(27, 65), (36, 71), (24, 84), (16, 82), (15, 76)],),
          ellipses=((9, 75, 22, 88), (16, 81, 28, 92)))
    layer(image, RED, polygons=([(27, 66), (33, 47), (52, 31), (70, 30), (85, 41), (85, 60),
                                  (72, 75), (49, 76), (37, 73)],))
    layer(image, IVORY, polygons=([(43, 47), (61, 39), (73, 41), (77, 49), (66, 46), (48, 54)],))
    layer(image, TEAL, polygons=(star(30, 26, 14, 5, points=4),))


def blood_money(image):
    layer(image, RED, polygons=([(47, 9), (68, 39), (75, 55), (71, 71), (62, 79),
                                  (43, 82), (25, 72), (22, 57), (30, 40)],))
    layer(image, BRONZE, ellipses=((47, 50, 90, 89),))
    layer(image, GOLD, ellipses=((50, 48, 87, 83),))
    layer(image, IVORY, polygons=(star(68, 66, 11, 5, points=4),))


def gild(image):
    layer(image, BRONZE, polygons=([(21, 54), (46, 43), (74, 48), (90, 65), (64, 84), (20, 82), (9, 72)],))
    layer(image, GOLD, polygons=([(20, 53), (47, 43), (74, 48), (89, 64), (62, 75), (11, 71)],))
    layer(image, IVORY, polygons=(star(66, 28, 21, 7, points=4), star(31, 39, 10, 4, points=4)))


def chill(image):
    layer(image, BLUE, polygons=([(51, 6), (70, 39), (81, 42), (74, 63), (50, 91), (25, 66),
                                   (17, 44), (31, 43)],))
    layer(image, ICE, polygons=([(51, 13), (62, 47), (50, 81), (35, 51)],))
    layer(image, IVORY, polygons=(star(72, 27, 12, 5, points=4),))


def cauterize(image):
    layer(image, RED, polygons=([(49, 88), (10, 49), (16, 31), (31, 26), (49, 40),
                                  (70, 26), (86, 31), (91, 49)],))
    layer(image, FIRE, polygons=([(51, 8), (58, 31), (70, 43), (65, 62), (50, 71), (38, 63),
                                   (32, 48), (43, 32), (45, 45)],))
    layer(image, IVORY, polygons=([(50, 40), (59, 52), (54, 61), (44, 60), (42, 53)],))


# Keep the atlas order in sync with spell_codes in sidebar_tab_icons.c.
ARTWORK = (
    ("POWER_POSSESS", possess), ("POWER_IMP", imp), ("POWER_SIGHT", sight), ("POWER_SPEED", speed),
    ("POWER_OBEY", obey), ("POWER_CALL_TO_ARMS", call_to_arms), ("POWER_CONCEAL", conceal),
    ("POWER_HOLD_AUDIENCE", hold_audience), ("POWER_CAVE_IN", cave_in), ("POWER_HEAL_CREATURE", heal),
    ("POWER_LIGHTNING", lightning), ("POWER_PROTECT", protect), ("POWER_CHICKEN", chicken),
    ("POWER_DISEASE", disease), ("POWER_ARMAGEDDON", armageddon), ("POWER_DESTROY_WALLS", destroy_walls),
    ("POWER_TUNNELLER", tunneller), ("POWER_VISION", vision), ("POWER_SLOW", slow), ("POWER_FLIGHT", flight),
    ("POWER_TIME_BOMB", time_bomb), ("POWER_REBOUND", rebound), ("POWER_FREEZE", freeze),
    ("POWER_ANNEX", annex), ("POWER_UNCLAIM", unclaim), ("POWER_VOLCANIC_BRIDGE", volcanic_bridge),
    ("POWER_WORKER_RALLY", worker_rally), ("POWER_IMPASSE", impasse), ("POWER_RECALL", recall),
    ("POWER_FORGE", forge), ("POWER_SHACKLE", shackle), ("POWER_ENRAGE", enrage), ("POWER_SHOCKWAVE", shockwave),
    ("POWER_MAGICAL_MEAT", magical_meat), ("POWER_BLOOD_MONEY", blood_money), ("POWER_GILD", gild),
    ("POWER_CHILL", chill), ("POWER_CAUTERIZE", cauterize),
)


def main():
    atlas = Image.new("RGBA", (len(ARTWORK) * SIZE, SIZE))
    for index, (_, draw) in enumerate(ARTWORK):
        image = Image.new("RGBA", (DRAW_SIZE, DRAW_SIZE))
        draw(image)
        atlas.paste(image.resize((SIZE, SIZE), Image.Resampling.LANCZOS), (index * SIZE, 0))
    root = Path(__file__).resolve().parent.parent
    atlas.save(root / "config/fxdata/sidebar-spells.png", optimize=True)


if __name__ == "__main__":
    main()
