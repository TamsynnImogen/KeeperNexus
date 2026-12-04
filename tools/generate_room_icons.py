#!/usr/bin/env python3
"""Draw the original coloured room emblems for the Keeper Nexus sidebar."""

from pathlib import Path

from PIL import Image

from generate_sidebar_icons import DRAW_SIZE, GOLD, SIZE, Mask, shade


BRONZE = ((220, 159, 108), (157, 92, 54), (94, 53, 34))
WOOD = ((191, 130, 78), (128, 76, 42), (76, 42, 26))
STEEL = ((216, 226, 225), (135, 161, 176), (62, 81, 105))
STONE = ((203, 200, 181), (144, 145, 127), (76, 85, 74))
IVORY = ((255, 244, 206), (223, 195, 142), (149, 111, 74))
TEAL = ((139, 229, 208), (49, 153, 159), (32, 75, 92))
BLUE = ((162, 199, 244), (66, 121, 181), (37, 65, 113))
VIOLET = ((216, 164, 229), (140, 75, 174), (80, 42, 105))
RED = ((255, 152, 114), (190, 67, 53), (100, 35, 35))
GREEN = ((212, 241, 148), (115, 174, 76), (52, 90, 44))
FIRE = ((255, 240, 161), (255, 164, 58), (178, 61, 27))


def layer(image, palette, *, polygons=(), ellipses=(), boxes=(), holes=()):
    mask = Mask()
    for points in polygons:
        mask.polygon(points)
    for bounds in ellipses:
        mask.ellipse(bounds)
    for bounds, radius in boxes:
        mask.box(bounds, radius)
    for points in holes:
        mask.polygon(points, 0)
    shade(image, mask.image, palette)


def treasury(image):
    layer(image, GOLD, ellipses=((54, 68, 84, 85), (65, 61, 90, 77), (12, 67, 40, 84)))
    layer(image, BRONZE, boxes=(((15, 28, 82, 74), 8),))
    layer(image, WOOD, boxes=(((19, 49, 78, 71), 3),))
    layer(image, GOLD, boxes=(((23, 28, 31, 74), 2), ((65, 28, 73, 74), 2),
                              ((16, 44, 82, 51), 2), ((40, 44, 58, 63), 3)))
    layer(image, BRONZE, boxes=(((46, 50, 52, 58), 2),))


def lair(image):
    layer(image, BRONZE, boxes=(((14, 48, 86, 77), 5), ((16, 71, 24, 83), 2), ((76, 70, 84, 83), 2)))
    layer(image, VIOLET, polygons=([(17, 69), (20, 52), (33, 47), (76, 47), (84, 55), (85, 69)],))
    layer(image, IVORY, boxes=(((61, 49, 80, 62), 5),))
    moon = Mask()
    moon.ellipse((34, 13, 62, 41))
    moon.ellipse((45, 9, 65, 33), 0)
    shade(image, moon.image, GOLD)


def hatchery(image):
    layer(image, WOOD, polygons=([(12, 68), (25, 58), (74, 58), (88, 68), (72, 84), (29, 84)],))
    layer(image, GREEN, polygons=([(17, 69), (27, 62), (74, 62), (83, 69), (65, 77), (34, 77)],))
    layer(image, IVORY, ellipses=((32, 19, 69, 72),))
    layer(image, BRONZE, polygons=([(34, 50), (44, 43), (50, 49), (55, 42), (65, 46),
                                    (59, 48), (53, 56), (45, 51), (36, 56)],))
    layer(image, GOLD, polygons=([(27, 73), (47, 74), (68, 70), (80, 73), (67, 80), (39, 82)],))


def training(image):
    layer(image, WOOD, boxes=(((44, 48, 56, 84), 2), ((27, 77, 73, 86), 3), ((13, 38, 87, 48), 3)))
    layer(image, GOLD, ellipses=((39, 11, 61, 34),))
    layer(image, RED, polygons=([(30, 35), (43, 32), (50, 39), (57, 32), (70, 35),
                                  (66, 60), (58, 70), (42, 70), (34, 60)],))
    layer(image, IVORY, ellipses=((40, 44, 60, 64),))
    layer(image, RED, ellipses=((46, 50, 54, 58),))


def library(image):
    layer(image, BLUE, polygons=([(10, 31), (27, 25), (49, 32), (73, 25), (90, 31),
                                   (90, 77), (72, 74), (50, 82), (29, 74), (10, 77)],))
    layer(image, IVORY, polygons=([(15, 28), (29, 24), (47, 31), (47, 73), (29, 66), (15, 69)],
                                    [(53, 31), (71, 24), (85, 28), (85, 69), (71, 66), (53, 73)]))
    layer(image, BRONZE, polygons=([(22, 40), (39, 43), (39, 47), (22, 44)],
                                     [(22, 50), (39, 53), (39, 57), (22, 54)],
                                     [(61, 43), (78, 40), (78, 44), (61, 47)],
                                     [(61, 53), (78, 50), (78, 54), (61, 57)]))
    layer(image, RED, polygons=([(52, 31), (60, 29), (60, 57), (56, 53), (52, 58)],))


def bridge(image):
    layer(image, TEAL, polygons=([(12, 74), (24, 69), (39, 73), (50, 69), (62, 73),
                                   (75, 69), (88, 76), (75, 82), (62, 78), (50, 83),
                                   (38, 78), (24, 82), (12, 79)],))
    layer(image, WOOD, polygons=([(11, 45), (30, 31), (48, 27), (69, 31), (89, 45), (89, 69),
                                   (76, 69), (70, 57), (60, 50), (50, 48), (40, 50),
                                   (29, 57), (24, 69), (11, 69)],))
    layer(image, BRONZE, polygons=([(11, 42), (30, 28), (48, 24), (69, 28), (89, 42),
                                     (89, 49), (68, 37), (48, 33), (30, 37), (11, 49)],))
    layer(image, GOLD, boxes=(((21, 42, 27, 56), 1), ((47, 29, 53, 44), 1), ((73, 42, 79, 56), 1)))


def guard_post(image):
    layer(image, STONE, polygons=([(27, 38), (73, 38), (69, 76), (78, 80), (78, 87),
                                    (22, 87), (22, 80), (31, 76)],))
    layer(image, BLUE, polygons=([(22, 38), (49, 20), (78, 38), (78, 46), (22, 46)],))
    layer(image, TEAL, polygons=([(48, 11), (77, 11), (68, 18), (76, 25), (48, 25)],))
    layer(image, GOLD, boxes=(((39, 49, 61, 69), 5),))
    layer(image, WOOD, boxes=(((47, 50, 53, 68), 1),))


def workshop(image):
    layer(image, BRONZE, boxes=(((60, 14, 71, 52), 2), ((46, 27, 85, 39), 2)),
          ellipses=((48, 17, 83, 51),))
    layer(image, GOLD, ellipses=((57, 25, 74, 42),))
    layer(image, STEEL, polygons=([(10, 47), (87, 47), (76, 59), (62, 61), (61, 70), (72, 78),
                                    (72, 84), (27, 84), (27, 78), (38, 70), (37, 61), (22, 59)],))
    layer(image, FIRE, polygons=([(23, 21), (27, 29), (34, 32), (27, 36), (23, 43),
                                   (19, 36), (11, 32), (19, 29)],))


def prison(image):
    layer(image, TEAL, polygons=([(20, 31), (32, 17), (68, 17), (80, 31), (80, 83), (20, 83)],),
          holes=([(27, 34), (37, 25), (63, 25), (73, 34), (73, 76), (27, 76)],))
    layer(image, STEEL, boxes=(((35, 28, 42, 79), 2), ((47, 23, 54, 79), 2),
                               ((59, 28, 66, 79), 2), ((21, 44, 79, 51), 2)))
    layer(image, GOLD, boxes=(((44, 51, 62, 69), 3),))
    layer(image, BRONZE, boxes=(((51, 55, 56, 64), 2),))


def torture(image):
    frame = Mask()
    frame.ellipse((21, 17, 79, 75))
    frame.ellipse((31, 27, 69, 65), 0)
    frame.box((45, 22, 55, 70), 2)
    frame.box((26, 41, 74, 51), 2)
    frame.box((45, 69, 55, 86), 2)
    frame.box((26, 78, 74, 86), 2)
    shade(image, frame.image, RED)
    layer(image, STEEL, ellipses=((43, 39, 57, 53),))
    layer(image, BRONZE, polygons=([(82, 31), (90, 43), (88, 60), (80, 66),
                                     (74, 58), (79, 48), (80, 56), (83, 53)],))


def barracks(image):
    layer(image, BLUE, polygons=([(49, 25), (76, 33), (73, 62), (64, 74), (49, 84),
                                   (35, 74), (26, 62), (23, 33)],))
    layer(image, STEEL, polygons=([(20, 13), (34, 19), (69, 62), (61, 69), (24, 28)],
                                    [(80, 13), (76, 28), (39, 69), (31, 62), (66, 19)]))
    layer(image, GOLD, polygons=([(26, 54), (44, 72), (38, 78), (20, 60)],
                                   [(74, 54), (80, 60), (62, 78), (56, 72)],
                                   [(28, 63), (36, 71), (23, 84), (15, 77)],
                                   [(72, 63), (85, 77), (77, 84), (64, 71)]))


def temple(image):
    layer(image, VIOLET, polygons=([(16, 75), (29, 75), (29, 66), (38, 66), (38, 54), (62, 54),
                                     (62, 66), (71, 66), (71, 75), (84, 75), (84, 85), (16, 85)],))
    layer(image, TEAL, polygons=([(47, 13), (60, 25), (60, 35), (66, 29), (66, 42),
                                   (61, 50), (49, 55), (38, 50), (33, 41), (39, 28),
                                   (43, 33), (49, 24)],))
    layer(image, IVORY, polygons=([(49, 32), (55, 40), (52, 48), (46, 47), (43, 42)],))
    layer(image, GOLD, boxes=(((32, 65, 68, 70), 2), ((23, 76, 77, 80), 2)))


def graveyard(image):
    layer(image, GREEN, polygons=([(12, 81), (24, 69), (34, 76), (60, 72), (69, 77),
                                    (77, 67), (89, 81), (74, 87), (26, 87)],))
    layer(image, STONE, polygons=([(29, 74), (33, 30), (41, 20), (57, 17), (67, 24),
                                    (71, 33), (72, 74), (79, 80), (25, 80)],))
    layer(image, STEEL, boxes=(((44, 29, 54, 64), 2), ((36, 39, 62, 48), 2)))
    layer(image, IVORY, polygons=([(58, 52), (62, 62), (58, 67), (65, 74), (65, 64)],))


def scavenger(image):
    layer(image, BRONZE, polygons=([(50, 12), (59, 31), (74, 27), (72, 42), (88, 50),
                                     (72, 58), (74, 73), (59, 69), (50, 88), (41, 69),
                                     (26, 73), (28, 58), (12, 50), (28, 42), (26, 27), (41, 31)],))
    layer(image, GREEN, polygons=([(17, 50), (31, 38), (50, 33), (69, 38), (83, 50),
                                    (69, 62), (50, 67), (31, 62)],))
    layer(image, TEAL, ellipses=((36, 36, 64, 64),))
    layer(image, BLUE, ellipses=((45, 37, 55, 62),))
    layer(image, IVORY, ellipses=((43, 42, 49, 48),))


def alchemy(image):
    layer(image, BRONZE, boxes=(((44, 13, 63, 26), 3), ((40, 22, 67, 31), 3)))
    layer(image, TEAL, polygons=([(44, 29), (63, 29), (63, 43), (79, 66), (76, 76), (68, 82),
                                   (37, 82), (28, 76), (26, 66), (44, 43)],))
    layer(image, GREEN, polygons=([(34, 62), (50, 57), (61, 62), (71, 59), (75, 68), (69, 76),
                                    (37, 76), (31, 70)],), ellipses=((46, 44, 54, 52), (57, 49, 63, 55)))
    layer(image, IVORY, boxes=(((44, 29, 49, 44), 2),))
    layer(image, VIOLET, ellipses=((72, 33, 82, 43), (79, 20, 86, 27)))


def arena(image):
    layer(image, BRONZE, ellipses=((10, 48, 90, 86),))
    layer(image, RED, ellipses=((16, 49, 84, 75),))
    layer(image, GOLD, polygons=([(13, 60), (28, 71), (73, 71), (87, 60), (84, 72),
                                  (72, 82), (28, 82), (16, 73)],))
    layer(image, STEEL, polygons=([(25, 15), (38, 19), (69, 50), (60, 58), (29, 29)],
                                   [(75, 15), (70, 29), (40, 58), (31, 50), (62, 19)]))
    layer(image, GOLD, polygons=([(33, 44), (47, 58), (42, 63), (27, 50)],
                                  [(67, 44), (73, 50), (58, 63), (53, 58)]))
    layer(image, WOOD, polygons=([(36, 54), (41, 59), (32, 68), (26, 63)],
                                  [(64, 54), (74, 63), (68, 68), (59, 59)]))


def beast_den(image):
    layer(image, STONE, polygons=([(10, 70), (14, 44), (26, 22), (42, 15), (60, 15), (75, 25),
                                   (86, 44), (90, 72), (80, 81), (21, 81)],))
    layer(image, WOOD, polygons=([(20, 71), (25, 45), (39, 31), (61, 31),
                                  (75, 45), (81, 71), (71, 77), (29, 77)],))
    layer(image, IVORY, ellipses=((31, 45, 40, 56), (42, 37, 49, 49), (51, 37, 58, 49), (60, 45, 69, 56)),
        polygons=([(35, 65), (40, 57), (50, 52), (60, 57), (65, 65), (58, 72), (42, 72)],))
    layer(image, GREEN, polygons=([(15, 69), (21, 57), (28, 72), (22, 80)],
                                   [(76, 72), (82, 59), (88, 71), (84, 79)]))


def spirit_chamber(image):
    layer(image, STONE, polygons=([(20, 76), (29, 68), (71, 68), (80, 76), (80, 84), (20, 84)],))
    layer(image, VIOLET, polygons=([(26, 68), (38, 62), (63, 62), (74, 68), (68, 76), (32, 76)],))
    layer(image, TEAL, polygons=([(35, 64), (31, 49), (33, 34), (43, 19), (57, 11), (52, 25),
                                  (68, 38), (70, 52), (65, 62), (54, 70), (53, 62), (43, 70)],))
    layer(image, IVORY, ellipses=((41, 38, 48, 47), (55, 36, 62, 45)),
        polygons=([(70, 19), (73, 13), (76, 19), (82, 22), (76, 25), (73, 31), (70, 25), (64, 22)],))


def tavern(image):
    layer(image, BRONZE, boxes=(((62, 35, 88, 68), 9),))
    layer(image, WOOD, boxes=(((68, 41, 80, 61), 4), ((20, 29, 72, 79), 10)))
    layer(image, BRONZE, boxes=(((25, 34, 34, 75), 3), ((51, 34, 59, 75), 3)))
    layer(image, GOLD, boxes=(((19, 36, 73, 43), 2), ((19, 67, 73, 74), 2)))
    layer(image, IVORY, ellipses=((16, 23, 36, 41), (28, 15, 50, 41), (42, 19, 62, 42), (58, 23, 74, 40)),
        boxes=(((21, 30, 70, 39), 2), ((31, 33, 41, 48), 4)))


def entrance(image):
    layer(image, BRONZE, polygons=([(10, 79), (14, 43), (25, 24), (50, 13), (75, 24),
                                      (86, 43), (90, 79)],))
    layer(image, VIOLET, polygons=([(23, 75), (26, 47), (33, 32), (50, 24), (67, 32), (74, 47), (77, 75)],))
    layer(image, TEAL, ellipses=((33, 42, 67, 73),))
    layer(image, GOLD, boxes=(((10, 77, 90, 86), 3),))


def heart(image):
    layer(image, BRONZE, ellipses=((13, 63, 87, 89),))
    layer(image, RED, polygons=([(50, 74), (22, 44), (22, 25), (35, 13), (50, 24),
                                  (65, 13), (78, 25), (78, 44)],))
    layer(image, FIRE, polygons=([(48, 28), (42, 43), (57, 48), (52, 63), (66, 45), (52, 40), (59, 29)],))


def casino(image):
    layer(image, BRONZE, ellipses=((57, 52, 90, 86),))
    layer(image, GOLD, ellipses=((59, 47, 90, 81),))
    layer(image, RED, polygons=([(26, 17), (66, 25), (72, 54), (38, 77), (12, 55)],))
    layer(image, VIOLET, polygons=([(38, 77), (72, 54), (66, 25), (56, 51)],))
    layer(image, FIRE, polygons=([(14, 52), (27, 19), (64, 27), (54, 50), (38, 70)],))
    layer(image, IVORY, ellipses=((24, 39, 31, 46), (41, 33, 48, 40), (39, 53, 46, 60), (60, 51, 67, 58)))


# Keep the atlas order in sync with room_codes in sidebar_tab_icons.c.
ARTWORK = (
    ("Treasury", treasury), ("Lair", lair), ("Hatchery", hatchery), ("Training Room", training),
    ("Library", library), ("Bridge", bridge), ("Guard Post", guard_post), ("Workshop", workshop),
    ("Prison", prison), ("Torture Chamber", torture), ("Barracks", barracks), ("Temple", temple),
    ("Graveyard", graveyard), ("Scavenger Room", scavenger), ("Alchemy Lab", alchemy),
    ("Arena", arena), ("Beast Den", beast_den), ("Spirit Chamber", spirit_chamber), ("Tavern", tavern),
    ("Entrance", entrance), ("Dungeon Heart", heart), ("Casino", casino),
)


def main():
    atlas = Image.new("RGBA", (len(ARTWORK) * SIZE, SIZE))
    for index, (_, draw) in enumerate(ARTWORK):
        image = Image.new("RGBA", (DRAW_SIZE, DRAW_SIZE))
        draw(image)
        atlas.paste(image.resize((SIZE, SIZE), Image.Resampling.LANCZOS), (index * SIZE, 0))
    root = Path(__file__).resolve().parent.parent
    atlas.save(root / "config/fxdata/sidebar-rooms.png", optimize=True)


if __name__ == "__main__":
    main()
