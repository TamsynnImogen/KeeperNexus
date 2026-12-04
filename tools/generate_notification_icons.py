#!/usr/bin/env python3
"""Draw the default Keeper Nexus notification emblems."""

from pathlib import Path

from PIL import Image

from generate_craft_icons import STEEL, STONE
from generate_room_icons import BLUE, BRONZE, FIRE, GREEN, IVORY, RED, TEAL, VIOLET, WOOD, layer
from generate_sidebar_icons import DRAW_SIZE, GOLD, SIZE
from generate_spell_icons import forge, star


def warning(image):
    layer(image, GOLD, polygons=([(50, 12), (91, 84), (9, 84)],))
    layer(image, WOOD, boxes=(((46, 35, 54, 60), 2),))
    layer(image, WOOD, ellipses=((45, 66, 55, 76),))


def combat(image):
    layer(image, STEEL, polygons=([(16, 13), (35, 21), (74, 62), (63, 73), (24, 33)],
                                   [(84, 13), (76, 33), (37, 73), (26, 62), (65, 21)]))
    layer(image, GOLD, polygons=([(27, 55), (46, 74), (40, 81), (20, 62)],
                                  [(73, 55), (80, 62), (60, 81), (54, 74)]))
    layer(image, WOOD, polygons=([(30, 68), (35, 74), (21, 91), (14, 84)],
                                  [(70, 68), (86, 84), (79, 91), (65, 74)]))


def scroll(image):
    layer(image, BRONZE, boxes=(((12, 19, 84, 37), 7), ((18, 66, 89, 85), 7)))
    layer(image, IVORY, boxes=(((23, 22, 75, 80), 3),))
    layer(image, WOOD, boxes=(((34, 35, 66, 42), 1), ((34, 49, 63, 56), 1), ((34, 63, 58, 70), 1)))
    layer(image, RED, ellipses=((62, 61, 80, 79),))


def breach(image):
    layer(image, STONE, boxes=(((12, 24, 42, 39), 2), ((56, 24, 88, 39), 2),
                                ((10, 42, 35, 58), 2), ((66, 42, 90, 58), 2),
                                ((12, 61, 41, 77), 2), ((61, 61, 88, 77), 2)))
    layer(image, FIRE, polygons=(star(51, 48, 27, 9, points=6),))


def creature(image):
    layer(image, IVORY, polygons=([(27, 35), (12, 17), (17, 43), (29, 49)],
                                   [(73, 35), (88, 17), (83, 43), (71, 49)]))
    layer(image, GREEN, polygons=([(27, 34), (50, 25), (73, 34), (78, 59), (64, 81), (36, 81), (22, 59)],))
    layer(image, WOOD, polygons=([(30, 44), (45, 48), (39, 55)], [(70, 44), (55, 48), (61, 55)]),
          boxes=(((37, 64, 63, 72), 3),))


def coin(image):
    layer(image, BRONZE, ellipses=((15, 16, 87, 88),))
    layer(image, GOLD, ellipses=((18, 14, 82, 79),))
    layer(image, BRONZE, ellipses=((28, 23, 72, 70),))
    layer(image, IVORY, polygons=(star(50, 46, 16, 6, points=4),))


def compass(image):
    layer(image, BRONZE, ellipses=((12, 12, 88, 88),))
    layer(image, BLUE, ellipses=((21, 21, 79, 79),))
    layer(image, IVORY, polygons=([(64, 31), (56, 56), (35, 69), (44, 43)],))
    layer(image, RED, polygons=([(64, 31), (56, 56), (44, 43)],))


def magic(image):
    layer(image, VIOLET, ellipses=((23, 22, 77, 76),))
    layer(image, IVORY, polygons=(star(50, 49, 34, 10, points=4),))
    layer(image, TEAL, polygons=(star(76, 25, 13, 4, points=4), star(24, 72, 10, 4, points=4)))


def flag(image):
    layer(image, GOLD, boxes=(((25, 13, 32, 87), 2),))
    layer(image, RED, polygons=([(32, 17), (85, 17), (71, 37), (85, 57), (32, 57)],))
    layer(image, IVORY, polygons=(star(53, 36, 11, 4, points=4),))


def alarm(image):
    layer(image, BRONZE, polygons=([(19, 70), (28, 58), (31, 36), (42, 21), (58, 21),
                                     (69, 36), (72, 58), (81, 70)],))
    layer(image, GOLD, boxes=(((19, 66, 81, 74), 2),))
    layer(image, GOLD, ellipses=((42, 76, 58, 88),))
    layer(image, IVORY, polygons=([(17, 22), (27, 26), (18, 48), (12, 45)],
                                   [(83, 22), (88, 45), (82, 48), (73, 26)]))


def food(image):
    layer(image, IVORY, ellipses=((18, 61, 33, 77), (24, 68, 41, 84)),
          polygons=([(31, 58), (43, 68), (34, 77), (25, 67)],))
    layer(image, RED, polygons=([(33, 59), (40, 38), (55, 25), (73, 24), (85, 36), (87, 48),
                                  (74, 68), (51, 72), (39, 68)],))
    layer(image, FIRE, ellipses=((48, 34, 73, 51),))


def crate(image):
    layer(image, WOOD, boxes=(((12, 25, 88, 79), 5),))
    layer(image, BRONZE, boxes=(((17, 29, 26, 75), 1), ((74, 29, 83, 75), 1)))
    layer(image, GOLD, boxes=(((14, 33, 86, 40), 1), ((14, 63, 86, 70), 1)))
    layer(image, IVORY, polygons=(star(51, 51, 16, 6, points=4),))


def blocked(image):
    layer(image, STONE, boxes=(((15, 20, 85, 80), 4),))
    layer(image, RED, polygons=([(22, 32), (32, 22), (78, 68), (68, 78)],
                                  [(78, 32), (68, 22), (22, 68), (32, 78)]))


def generous_payout(image):
    layer(image, TEAL, ellipses=((11, 11, 89, 89),))
    layer(image, IVORY, polygons=([(50, 19), (56, 41), (78, 50), (56, 57), (50, 81),
                                     (43, 57), (22, 50), (43, 41)],))
    layer(image, GOLD, ellipses=((44, 44, 56, 56),))


MANA = ((170, 214, 246), (64, 128, 196), (26, 54, 102))


def mana(image):
    """Mana: a faceted crystal in the mana bar's blue, with a violet glint."""
    layer(image, MANA, polygons=([(50, 6), (78, 30), (70, 78), (50, 94), (30, 78), (22, 30)],))
    layer(image, MANA, polygons=([(50, 16), (66, 32), (60, 70), (50, 82)],))
    layer(image, IVORY, polygons=([(50, 16), (40, 32), (44, 62), (50, 74), (46, 36)],))
    layer(image, VIOLET, polygons=(star(78, 18, 12, 4, points=4), star(22, 82, 8, 3, points=4)))


ARTWORK = (warning, combat, scroll, breach, creature, coin, compass, magic, flag, alarm, food, crate, blocked, forge, generous_payout, mana)


def main():
    atlas = Image.new("RGBA", (len(ARTWORK) * SIZE, SIZE))
    for index, draw in enumerate(ARTWORK):
        image = Image.new("RGBA", (DRAW_SIZE, DRAW_SIZE))
        draw(image)
        atlas.paste(image.resize((SIZE, SIZE), Image.Resampling.LANCZOS), (index * SIZE, 0))
    root = Path(__file__).resolve().parent.parent
    atlas.save(root / "config/fxdata/sidebar-notifications.png", optimize=True)


if __name__ == "__main__":
    main()
