#!/usr/bin/env python3
"""Draw the original coloured creature action emblems for the Keeper Nexus query panel.

Creature instances that mirror a Keeper spell reuse that spell's emblem so both stay identical.
Ranged variants of support spells add a small bronze arrow badge.
"""

import math
from pathlib import Path

from PIL import Image

from generate_sidebar_icons import DRAW_SIZE, EMBER, GLASS, GOLD, SIZE, Mask, shade
from generate_room_icons import BLUE, BRONZE, FIRE, GREEN, IVORY, RED, TEAL, VIOLET, WOOD, layer
from generate_craft_icons import STEEL, STONE, poison_gas, word_of_power
import generate_spell_icons as spells

ICE = spells.ICE
BONE = ((246, 238, 214), (204, 190, 156), (128, 110, 84))
ROT = ((214, 224, 150), (140, 160, 84), (74, 92, 50))
SHADOW = ((120, 100, 132), (66, 52, 80), (30, 22, 38))
BLOOD = ((240, 120, 110), (176, 34, 40), (92, 14, 22))


def rot(points, cx, cy, degrees):
    a = math.radians(degrees)
    c, s = math.cos(a), math.sin(a)
    return [(cx + (x - cx) * c - (y - cy) * s, cy + (x - cx) * s + (y - cy) * c) for x, y in points]


def ranged(draw):
    """A support spell cast on others: the spell emblem plus an arrow badge, bottom right."""
    def badge(image):
        draw(image)
        layer(image, BRONZE, ellipses=((60, 60, 96, 96),))
        layer(image, GOLD, polygons=([(66, 74), (80, 74), (80, 66), (92, 78), (80, 90), (80, 82), (66, 82)],))
    return badge


def sword(image):
    blade = rot([(47, 6), (53, 6), (55, 62), (45, 62)], 50, 50, 35)
    layer(image, STEEL, polygons=(blade,))
    layer(image, GOLD, polygons=(rot([(32, 62), (68, 62), (68, 70), (32, 70)], 50, 50, 35),))
    layer(image, WOOD, polygons=(rot([(46, 70), (54, 70), (54, 86), (46, 86)], 50, 50, 35),))
    layer(image, GOLD, ellipses=(tuple(v for v in (lambda p: (p[0] - 5, p[1] - 5, p[0] + 5, p[1] + 5))(
        rot([(50, 91)], 50, 50, 35)[0])),))


def fist(image):
    layer(image, STEEL, boxes=(((24, 30, 76, 72), 12),))
    for left in (26, 39, 52, 65):
        layer(image, STEEL, boxes=(((left, 22, left + 12, 46), 6),))
    layer(image, STEEL, boxes=(((14, 44, 32, 66), 8),))
    layer(image, BRONZE, boxes=(((28, 72, 72, 90), 4),))
    layer(image, GOLD, boxes=(((30, 76, 70, 81), 2),))


def arrow(image):
    shaft = rot([(47, 20), (53, 20), (53, 86), (47, 86)], 50, 50, 45)
    layer(image, WOOD, polygons=(shaft,))
    layer(image, STEEL, polygons=(rot([(50, 4), (62, 26), (38, 26)], 50, 50, 45),))
    layer(image, RED, polygons=(rot([(47, 70), (36, 92), (47, 86)], 50, 50, 45),
                                rot([(53, 70), (64, 92), (53, 86)], 50, 50, 45)))
    layer(image, FIRE, polygons=(rot([(50, 0), (58, 12), (50, 8), (42, 12)], 50, 50, 45),))


def fireball(image):
    layer(image, EMBER, polygons=([(30, 44), (66, 8), (60, 30), (90, 14), (70, 44), (92, 40), (58, 72)],))
    layer(image, FIRE, ellipses=((12, 40, 64, 92),))
    layer(image, GOLD, ellipses=((24, 52, 50, 78),))
    layer(image, IVORY, ellipses=((30, 58, 40, 68),))


def fire_bomb(image):
    layer(image, STEEL, ellipses=((16, 30, 76, 90),))
    layer(image, BRONZE, boxes=(((40, 22, 56, 34), 3),))
    layer(image, WOOD, polygons=([(52, 24), (68, 10), (72, 14), (56, 28)],))
    layer(image, FIRE, polygons=(spells.star(76, 12, 12, 5, 6),))
    layer(image, IVORY, ellipses=((26, 42, 38, 54),))


def teleport(image):
    spells.ring(VIOLET, image, (10, 20, 90, 80), (20, 30, 80, 70))
    spells.ring(TEAL, image, (24, 32, 76, 68), (32, 40, 68, 60))
    layer(image, IVORY, polygons=(spells.star(50, 50, 10, 4, 4, -45),))
    layer(image, GOLD, polygons=(spells.star(82, 18, 8, 3, 4, -45), spells.star(18, 82, 7, 3, 4, -45)))


def drain(image):
    layer(image, IVORY, polygons=([(26, 8), (42, 8), (34, 40)], [(58, 8), (74, 8), (66, 40)]))
    layer(image, BLOOD, polygons=([(50, 34), (68, 62), (70, 76), (62, 90), (50, 94), (38, 90), (30, 76), (32, 62)],))
    layer(image, BLOOD, ellipses=((30, 40, 38, 50), (62, 40, 70, 50)))
    layer(image, IVORY, polygons=([(42, 66), (46, 74), (42, 82), (38, 74)],))


def fear(image):
    layer(image, VIOLET, polygons=(spells.star(50, 48, 48, 34, 10),))
    layer(image, BONE, ellipses=((24, 14, 76, 66),))
    layer(image, BONE, boxes=(((34, 52, 66, 84), 6),))
    layer(image, SHADOW, ellipses=((32, 30, 46, 46), (54, 30, 68, 46)))
    layer(image, SHADOW, polygons=([(38, 58), (62, 58), (60, 80), (55, 74), (50, 82), (45, 74), (40, 80)],))


def missile(image):
    for i, (x, y) in enumerate(((16, 84), (28, 72), (40, 60))):
        layer(image, VIOLET, ellipses=((x - 5 + i, y - 5 + i, x + 5 - i, y + 5 - i),))
    layer(image, VIOLET, polygons=([(40, 46), (70, 16), (86, 14), (84, 30), (54, 60)],))
    layer(image, IVORY, polygons=(spells.star(76, 24, 14, 5, 4, -45),))


def navi_missile(image):
    for i, (x, y) in enumerate(((14, 78), (22, 62), (34, 50), (48, 46), (60, 50))):
        r = 3 + i
        layer(image, TEAL, ellipses=((x - r, y - r, x + r, y + r),))
    layer(image, TEAL, polygons=([(58, 52), (78, 22), (90, 18), (86, 32), (66, 60)],))
    layer(image, IVORY, polygons=(spells.star(82, 24, 14, 5, 4, -45),))
    spells.ring(RED, image, (66, 62, 94, 90), (72, 68, 88, 84))
    layer(image, RED, ellipses=((77, 73, 83, 79),))


def flame_breath(image):
    layer(image, GREEN, polygons=([(8, 34), (40, 22), (52, 30), (54, 56), (40, 66), (8, 58), (20, 46)],))
    layer(image, IVORY, polygons=([(40, 52), (46, 52), (43, 60)], [(30, 52), (36, 52), (33, 60)]))
    layer(image, GOLD, ellipses=((34, 30, 42, 38),))
    layer(image, FIRE, polygons=([(52, 34), (94, 14), (82, 44), (96, 52), (80, 62), (92, 84), (52, 58)],))
    layer(image, GOLD, polygons=([(56, 42), (80, 34), (72, 48), (84, 52), (70, 58), (56, 52)],))


def wind(image):
    for y, left, right in ((26, 8, 74), (50, 18, 88), (74, 8, 66)):
        layer(image, ICE, boxes=(((left, y - 4, right, y + 4), 4),))
        spells.ring(ICE, image, (right - 14, y - 18, right + 6, y + 4), (right - 6, y - 10, right - 2, y - 4))


def light(image):
    layer(image, GOLD, polygons=(spells.star(50, 50, 44, 18, 12),))
    layer(image, IVORY, ellipses=((30, 30, 70, 70),))
    layer(image, GOLD, ellipses=((40, 40, 60, 60),))


def fly(image):
    spells.flight(image)


def grenade(image):
    layer(image, GREEN, ellipses=((18, 28, 78, 88),))
    for x in (30, 48, 66):
        layer(image, ROT, boxes=(((x - 3, 32, x + 3, 84), 2),))
    layer(image, STEEL, boxes=(((38, 16, 58, 30), 3),))
    layer(image, STEEL, polygons=([(58, 18), (78, 10), (82, 16), (60, 26)],))
    spells.ring(STEEL, image, (68, 4, 92, 24), (74, 10, 86, 18))


def hailstorm(image):
    layer(image, STONE, ellipses=((10, 18, 50, 50), (30, 8, 74, 46), (54, 20, 90, 52)))
    layer(image, STONE, boxes=(((14, 32, 86, 52), 10),))
    for x, y in ((22, 62), (42, 72), (62, 62), (78, 76), (32, 86), (54, 88)):
        layer(image, ICE, polygons=([(x, y - 7), (x + 6, y), (x, y + 7), (x - 6, y)],))


def fart(image):
    layer(image, ROT, ellipses=((8, 40, 42, 74), (28, 22, 66, 60), (50, 36, 90, 76), (24, 52, 64, 90)))
    layer(image, GREEN, ellipses=((34, 40, 50, 56), (58, 54, 72, 68)))
    layer(image, GOLD, polygons=([(12, 18), (20, 10), (24, 22)], [(80, 14), (88, 22), (76, 26)]))


def dig(image):
    spells.tunneller(image)


def lizard(image):
    body = [(20, 52), (36, 40), (62, 40), (78, 50), (92, 46), (84, 58), (62, 62), (36, 62)]
    layer(image, GREEN, polygons=(body,))
    layer(image, GREEN, polygons=([(14, 50), (24, 44), (28, 58), (16, 58)],))
    for x, d in ((34, -1), (58, -1)):
        layer(image, GREEN, polygons=([(x, 42), (x + 6, 42), (x + 2, 24), (x - 6, 22)],
                                      [(x, 60), (x + 6, 60), (x + 2, 78), (x - 6, 80)]))
    layer(image, GOLD, ellipses=((18, 46, 24, 52),))
    layer(image, IVORY, polygons=(spells.star(50, 51, 6, 3, 4),))


def bird(image):
    layer(image, WOOD, polygons=([(10, 30), (44, 44), (40, 54), (14, 44)], [(90, 30), (56, 44), (60, 54), (86, 44)]))
    layer(image, BRONZE, ellipses=((34, 36, 66, 76),))
    layer(image, BRONZE, ellipses=((38, 18, 62, 42),))
    layer(image, GOLD, polygons=([(46, 32), (54, 32), (50, 42)],))
    layer(image, IVORY, ellipses=((42, 26, 48, 32), (52, 26, 58, 32)))
    layer(image, WOOD, polygons=([(42, 74), (50, 92), (58, 74)],))


def spiderling(image):
    for side in (1, -1):
        for y, reach in ((40, 30), (52, 36), (64, 34), (76, 26)):
            pts = [(50, y - 2), (50 + side * reach, y - 12), (50 + side * (reach + 8), y + 8),
                   (50 + side * (reach + 4), y + 10), (50 + side * reach, y - 4), (50, y + 3)]
            layer(image, SHADOW, polygons=(pts,))
    layer(image, SHADOW, ellipses=((30, 44, 70, 88), (36, 24, 64, 50)))
    layer(image, RED, ellipses=((40, 32, 47, 39), (53, 32, 60, 39)))
    layer(image, RED, polygons=([(50, 56), (58, 66), (50, 78), (42, 66)],))


def cripple(image):
    layer(image, BONE, boxes=(((42, 10, 58, 46), 4),))
    layer(image, BONE, ellipses=((34, 4, 50, 20), (50, 4, 66, 20)))
    layer(image, BONE, polygons=([(42, 54), (58, 50), (60, 84), (44, 84)],))
    layer(image, BONE, ellipses=((34, 78, 50, 94), (50, 78, 66, 94)))
    layer(image, RED, polygons=([(36, 46), (46, 42), (52, 50), (60, 44), (66, 52), (54, 58), (44, 52), (34, 56)],))


def cleanse(image):
    layer(image, BLUE, polygons=([(50, 8), (72, 44), (76, 62), (66, 80), (50, 86), (34, 80), (24, 62), (28, 44)],))
    layer(image, IVORY, polygons=([(40, 46), (44, 58), (40, 70), (36, 58)],))
    layer(image, GOLD, polygons=(spells.star(76, 22, 12, 4, 4), spells.star(22, 30, 8, 3, 4), spells.star(80, 76, 8, 3, 4)))


def call_grimalkin(image):
    layer(image, SHADOW, polygons=([(22, 40), (18, 8), (42, 30), (58, 30), (82, 8), (78, 40)],))
    layer(image, SHADOW, ellipses=((18, 24, 82, 84),))
    layer(image, GLASS, polygons=([(30, 48), (44, 44), (44, 54)], [(70, 48), (56, 44), (56, 54)]))
    layer(image, RED, polygons=([(45, 62), (55, 62), (50, 68)],))
    layer(image, IVORY, polygons=([(10, 64), (34, 66), (34, 70), (10, 70)], [(90, 64), (66, 66), (66, 70), (90, 70)]))


def call_skeletons(image):
    for angle in (35, -35):
        layer(image, BONE, polygons=(rot([(46, 6), (54, 6), (54, 94), (46, 94)], 50, 50, angle),))
        for end in ((50, 4), (50, 96)):
            px, py = rot([end], 50, 50, angle)[0]
            layer(image, BONE, ellipses=((px - 8, py - 6, px + 2, py + 4), (px - 2, py - 4, px + 8, py + 6)))
    layer(image, BONE, ellipses=((28, 18, 72, 62),))
    layer(image, BONE, boxes=(((36, 50, 64, 72), 5),))
    layer(image, SHADOW, ellipses=((35, 32, 47, 46), (53, 32, 65, 46)))


def raise_zombie(image):
    layer(image, WOOD, boxes=(((8, 74, 92, 92), 6),))
    layer(image, ROT, boxes=(((40, 36, 60, 80), 6),))
    for x, top in ((36, 16), (44, 8), (52, 8), (60, 14)):
        layer(image, ROT, boxes=(((x - 4, top, x + 4, 44), 4),))
    layer(image, ROT, polygons=([(28, 40), (40, 44), (40, 56), (26, 50)],))
    layer(image, VIOLET, polygons=(spells.star(82, 30, 10, 4, 4), spells.star(16, 26, 7, 3, 4)))


def zombie_host(image):
    layer(image, ROT, ellipses=((22, 14, 78, 74),))
    layer(image, ROT, boxes=(((32, 58, 68, 84), 8),))
    layer(image, SHADOW, ellipses=((32, 32, 46, 46), (56, 32, 70, 46)))
    layer(image, GLASS, ellipses=((37, 36, 42, 41),))
    layer(image, SHADOW, boxes=(((38, 62, 62, 70), 3),))
    layer(image, BONE, polygons=([(42, 62), (46, 62), (44, 68)], [(54, 62), (58, 62), (56, 68)]))
    layer(image, VIOLET, polygons=(spells.star(82, 74, 10, 4, 4),))


def mace(image):
    layer(image, WOOD, polygons=(rot([(46, 40), (54, 40), (54, 94), (46, 94)], 50, 50, 35),))
    cx, cy = rot([(50, 30)], 50, 50, 35)[0]
    layer(image, STEEL, polygons=(spells.star(cx, cy, 28, 16, 8),))
    layer(image, STEEL, ellipses=((cx - 17, cy - 17, cx + 17, cy + 17),))
    layer(image, BLOOD, ellipses=((cx - 5, cy - 5, cx + 5, cy + 5),))


def branding_iron(image):
    layer(image, WOOD, polygons=(rot([(46, 56), (54, 56), (54, 94), (46, 94)], 50, 50, -35),))
    layer(image, STEEL, polygons=(rot([(48, 26), (52, 26), (52, 58), (48, 58)], 50, 50, -35),))
    cx, cy = rot([(50, 20)], 50, 50, -35)[0]
    layer(image, FIRE, polygons=(spells.star(cx, cy, 20, 9, 5),))
    layer(image, GOLD, ellipses=((cx - 7, cy - 7, cx + 7, cy + 7),))


def iron_spike(image):
    layer(image, STEEL, polygons=([(50, 6), (64, 70), (36, 70)],))
    layer(image, STEEL, boxes=(((30, 68, 70, 80), 3),))
    layer(image, BLOOD, polygons=([(50, 6), (55, 30), (50, 38), (45, 30)],))
    layer(image, WOOD, boxes=(((20, 80, 80, 92), 4),))


def barbed_reel(image):
    for i, y in enumerate(range(6, 44, 9)):
        layer(image, STEEL, boxes=(((44, y, 56, y + 10), 4),) if i % 2 == 0 else (((47, y - 1, 53, y + 11), 3),))
    hook = Mask()
    hook.ellipse((22, 34, 78, 90))
    hook.ellipse((34, 46, 66, 78), 0)
    hook.box((22, 34, 50, 62), 0, 0)
    shade(image, hook.image, STEEL)
    layer(image, STEEL, boxes=(((44, 40, 56, 62), 3),))
    layer(image, STEEL, polygons=([(22, 60), (10, 50), (30, 58)], [(28, 62), (22, 44), (34, 56)]))
    layer(image, BLOOD, polygons=([(10, 50), (16, 54), (12, 58)],))


def whip(image):
    layer(image, WOOD, boxes=(((8, 66, 36, 82), 6),))
    layer(image, BRONZE, boxes=(((30, 68, 38, 80), 2),))
    pts = [(36 + 56 * t, 74 - 62 * t + 24 * math.sin(t * math.pi * 1.5)) for t in [i / 16 for i in range(17)]]
    upper = [(x, y - 6 * (1 - i / 16) - 1.5) for i, (x, y) in enumerate(pts)]
    lower = [(x, y + 6 * (1 - i / 16) + 1.5) for i, (x, y) in enumerate(pts)]
    layer(image, BRONZE, polygons=(upper + lower[::-1],))
    layer(image, IVORY, polygons=(spells.star(90, 12, 12, 4, 4),))


def heretics_fork(image):
    layer(image, BRONZE, boxes=(((10, 40, 90, 60), 8),))
    layer(image, GOLD, boxes=(((14, 46, 86, 54), 3),))
    layer(image, STEEL, boxes=(((44, 18, 56, 82), 4),))
    for y0, d in ((18, -1), (82, 1)):
        for dx in (-7, 7):
            layer(image, STEEL, polygons=([(50 + dx - 4, y0), (50 + dx, y0 + d * 16), (50 + dx + 4, y0)],))


def eye(image, cx=50, cy=50, r=30, iris=GREEN):
    layer(image, IVORY, ellipses=((cx - r, cy - r, cx + r, cy + r),))
    layer(image, iris, ellipses=((cx - r * 0.5, cy - r * 0.5, cx + r * 0.5, cy + r * 0.5),))
    layer(image, SHADOW, ellipses=((cx - r * 0.22, cy - r * 0.22, cx + r * 0.22, cy + r * 0.22),))


def eye_bash(image):
    for a in range(0, 360, 45):
        layer(image, GOLD, polygons=(rot([(48, 2), (52, 2), (51, 16), (49, 16)], 50, 50, a),))
    eye(image, 50, 50, 28, RED)
    layer(image, BLOOD, polygons=([(24, 64), (36, 70), (30, 84), (18, 78)],))


def eye_slow_beam(image):
    eye(image, 26, 34, 20, TEAL)
    layer(image, TEAL, polygons=([(40, 40), (94, 60), (94, 92), (36, 48)],))
    layer(image, IVORY, polygons=([(62, 64), (82, 64), (72, 76)], [(62, 88), (82, 88), (72, 76)]))


def solar_flare(image):
    layer(image, FIRE, polygons=(spells.star(50, 50, 46, 22, 9),))
    layer(image, GOLD, polygons=(spells.star(50, 50, 34, 22, 9, -70),))
    eye(image, 50, 50, 18, FIRE)


def nerve_spawn(image):
    layer(image, STONE, boxes=(((10, 76, 90, 92), 6),))
    layer(image, BLOOD, polygons=([(34, 78), (66, 78), (58, 48), (64, 14), (50, 34), (42, 52)],))
    layer(image, VIOLET, polygons=(spells.star(80, 24, 10, 4, 4), spells.star(20, 40, 7, 3, 4)))


def popeye(image):
    for a in range(0, 360, 40):
        layer(image, BLOOD, polygons=(rot([(46, 4), (54, 4), (50, 20)], 50, 50, a),))
    eye(image, 50, 50, 26, VIOLET)
    layer(image, SHADOW, polygons=([(38, 22), (46, 40), (40, 46), (54, 62), (50, 46), (58, 42)],))


def claw(image):
    for dx in (-18, 0, 18):
        layer(image, BONE, polygons=([(30 + dx, 90), (40 + dx, 90), (66 + dx, 20), (58 + dx, 6), (52 + dx, 22)],))
    layer(image, BLOOD, polygons=([(64, 14), (72, 30), (66, 40)],))


def fire_spit(image):
    layer(image, GREEN, polygons=([(6, 40), (30, 30), (40, 40), (36, 60), (6, 56)],))
    layer(image, GOLD, ellipses=((22, 36, 30, 44),))
    for i, (x, y, r) in enumerate(((52, 46, 9), (70, 38, 7), (86, 30, 5), (64, 60, 6), (82, 56, 4))):
        layer(image, FIRE, polygons=([(x - r, y), (x, y - 2.2 * r), (x + r, y), (x, y + r)],))


def tail_whip(image):
    pts = [(14 + 2 * i, 0) for i in range(1)]
    outer = []
    inner = []
    for i in range(20):
        a = math.radians(200 + i * 14)
        rr = 40 - i * 1.4
        w = 8 - i * 0.35
        outer.append((50 + (rr + w) * math.cos(a), 50 + (rr + w) * math.sin(a)))
        inner.append((50 + (rr - w) * math.cos(a), 50 + (rr - w) * math.sin(a)))
    layer(image, RED, polygons=(outer + inner[::-1],))
    tx, ty = outer[-1]
    layer(image, GOLD, polygons=([(tx, ty), (tx + 12, ty - 6), (tx + 4, ty + 10)],))
    for a in (150, 170, 190):
        layer(image, GOLD, polygons=(rot([(10, 48), (24, 50), (10, 52)], 50, 50, a - 180),))


# Keep the atlas order in sync with action_codes in sidebar_tab_icons.c.
ARTWORK = (
    ("SWING_WEAPON_SWORD", sword), ("SWING_WEAPON_FIST", fist), ("FIRE_ARROW", arrow),
    ("FIREBALL", fireball), ("FIRE_BOMB", fire_bomb), ("FREEZE", spells.freeze), ("ARMOUR", spells.protect),
    ("LIGHTNING", spells.lightning), ("REBOUND", spells.rebound), ("HEAL", spells.heal),
    ("POISON_CLOUD", poison_gas), ("INVISIBILITY", spells.conceal), ("TELEPORT", teleport),
    ("SPEED", spells.speed), ("SLOW", spells.slow), ("DRAIN", drain), ("FEAR", fear), ("MISSILE", missile),
    ("NAVIGATING_MISSILE", navi_missile), ("FLAME_BREATH", flame_breath), ("WIND", wind), ("LIGHT", light),
    ("FLY", fly), ("SIGHT", spells.sight), ("GRENADE", grenade), ("HAILSTORM", hailstorm),
    ("WORD_OF_POWER", word_of_power), ("FART", fart), ("DIG", dig), ("FIRST_PERSON_DIG", dig),
    ("LIZARD", lizard), ("CAST_SPELL_DISEASE", spells.disease), ("CAST_SPELL_CHICKEN", spells.chicken),
    ("CAST_SPELL_TIME_BOMB", spells.time_bomb), ("BIRD", bird), ("SPIDERLING", spiderling),
    ("RANGED_HEAL", ranged(spells.heal)), ("RANGED_SPEED", ranged(spells.speed)),
    ("RANGED_ARMOUR", ranged(spells.protect)), ("RANGED_REBOUND", ranged(spells.rebound)),
    ("CRIPPLE", cripple), ("CLEANSE", cleanse), ("RANGED_CLEANSE", ranged(cleanse)),
    ("CULTIST_CALL_GRIMALKIN", call_grimalkin), ("CULTIST_CALL_SKELETONS", call_skeletons),
    ("CULTIST_RAISE_ZOMBIE", raise_zombie), ("CULTIST_ZOMBIE_HOST", zombie_host),
    # installed runtime mods (out/stock-run/mods): Torturer, Scavenger Eye, DK2 Salamander
    ("TORTURER_MELEE", mace), ("TORTURER_BRANDING_IRON", branding_iron), ("TORTURER_SPIKE", iron_spike),
    ("TORTURER_BARBED_REEL", barbed_reel), ("TORTURER_WHIP", whip), ("TORTURER_HERETICSFORK", heretics_fork),
    ("SCAVENGER_EYE_BASH", eye_bash), ("SCAVENGER_EYE_DRAIN", drain), ("SCAVENGER_EYE_SLOW_BEAM", eye_slow_beam),
    ("SCAVENGER_EYE_SOLARFLARE", solar_flare), ("SCAVENGER_EYE_NERVE_SPAWN", nerve_spawn),
    ("SCAVENGER_EYE_POPEYE", popeye), ("DK2_SALAMANDER_MELEE", claw), ("DK2_SALAMANDER_SPIT", fire_spit),
    ("DK2_SALAMANDER_TAILWHIP", tail_whip), ("DK2_SALAMANDER_FIREBALL", fireball),
)


def render(draw):
    image = Image.new("RGBA", (DRAW_SIZE, DRAW_SIZE))
    draw(image)
    return image.resize((SIZE, SIZE), Image.Resampling.LANCZOS)


def main():
    import sys
    atlas = Image.new("RGBA", (len(ARTWORK) * SIZE, SIZE))
    for index, (_, draw) in enumerate(ARTWORK):
        atlas.paste(render(draw), (index * SIZE, 0))
    root = Path(__file__).resolve().parent.parent
    atlas.save(root / "config/fxdata/sidebar-actions.png", optimize=True)
    if "--preview" in sys.argv:
        from PIL import ImageDraw
        cols = 8
        rows = (len(ARTWORK) + cols - 1) // cols
        sheet = Image.new("RGBA", (cols * 140, rows * 150), (58, 40, 28, 255))
        text = ImageDraw.Draw(sheet)
        for index, (code, _) in enumerate(ARTWORK):
            x, y = (index % cols) * 140, (index // cols) * 150
            sheet.alpha_composite(atlas.crop((index * SIZE, 0, index * SIZE + SIZE, SIZE)), (x + 6, y + 2))
            text.text((x + 6, y + 132), code[:22], fill=(240, 220, 170))
        sheet.save(sys.argv[sys.argv.index("--preview") + 1])


if __name__ == "__main__":
    main()
