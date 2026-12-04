"""Original Keeper Nexus heraldry for the compact creature badges."""

from PIL import Image

from generate_sidebar_icons import DRAW_SIZE, EMBER, GLASS, GOLD, STONE, UNIT, VIOLET, Mask, shade


FROST = ((225, 244, 255), (135, 182, 231), (65, 99, 157))
CINDER = ((255, 203, 138), (189, 89, 54), (112, 44, 35))

def stroke(mark, points, width, fill=255):
    mark.draw.line([(round(x * UNIT), round(y * UNIT)) for x, y in points],
                   fill, width=round(width * UNIT), joint="curve")


def spark(mark, x, y, radius):
    small = radius * .3
    mark.polygon([(x, y-radius), (x+small, y-small), (x+radius, y), (x+small, y+small),
                  (x, y+radius), (x-small, y+small), (x-radius, y), (x-small, y-small)])


def bile_demon(m):
    m.polygon([(19, 49), (81, 49), (89, 57), (77, 63), (72, 79), (63, 87), (37, 87),
               (28, 79), (23, 63), (11, 57)])
    m.box((27, 51, 73, 58), 3, 0)
    m.ellipse((30, 29, 42, 42))
    m.ellipse((53, 15, 65, 28))
    m.ellipse((61, 32, 75, 46))
    m.polygon([(43, 69), (50, 62), (57, 69), (50, 76)], 0)


def black_knight(m):
    m.polygon([(20, 71), (20, 42), (30, 18), (49, 27), (73, 16), (82, 42),
               (80, 74), (56, 89), (45, 89)])
    m.polygon([(28, 42), (46, 49), (44, 59), (29, 53)], 0)
    m.polygon([(73, 42), (54, 49), (56, 59), (73, 53)], 0)
    m.polygon([(46, 68), (54, 62), (53, 84), (47, 87)], 0)


def dark_angel(m):
    m.ellipse((34, 12, 66, 27))
    m.ellipse((41, 17, 59, 23), 0)
    for side in (-1, 1):
        m.polygon([(50+side*x, y) for x, y in ((7, 44), (20, 34), (39, 28), (35, 53),
                  (29, 48), (29, 65), (23, 60), (23, 77), (11, 70))])
    m.polygon([(50, 39), (60, 54), (50, 83), (40, 54)])


def dark_elf(m):
    m.ellipse((16, 13, 79, 77))
    m.ellipse((28, 10, 82, 65), 0)
    m.polygon([(27, 77), (38, 68), (51, 70), (80, 30), (84, 58), (66, 87), (50, 86), (40, 93)])
    m.polygon([(60, 73), (67, 62), (72, 61), (65, 79)], 0)


def dwarf(m):
    m.polygon([(15, 43), (28, 43), (29, 24), (40, 15), (60, 15), (72, 24), (73, 43),
               (85, 43), (85, 52), (74, 52), (73, 72), (50, 89), (27, 72), (26, 52), (15, 52)])
    m.box((26, 44, 74, 50), 2, 0)
    m.polygon([(34, 60), (45, 69), (43, 78), (33, 69)], 0)
    m.polygon([(66, 60), (55, 69), (57, 78), (67, 69)], 0)
    m.box((46, 23, 54, 36), 2, 0)


def archer(m):
    stroke(m, [(42, 13), (60, 22), (72, 40), (73, 59), (61, 77), (42, 87)], 9)
    stroke(m, [(42, 15), (49, 50), (42, 85)], 5)
    m.polygon([(13, 44), (76, 44), (76, 36), (90, 50), (76, 64), (76, 55), (13, 55), (20, 50)])


def fairy(m):
    m.polygon([(44, 56), (17, 52), (13, 34), (33, 36), (47, 49)])
    m.polygon([(56, 52), (63, 24), (85, 15), (87, 35), (72, 52)])
    stroke(m, [(34, 85), (56, 49)], 9)
    spark(m, 62, 48, 15)
    spark(m, 79, 71, 8)


def firefly(m):
    m.polygon([(38, 33), (16, 34), (11, 49), (16, 67), (37, 54)])
    m.polygon([(62, 33), (84, 34), (89, 49), (84, 67), (63, 54)])
    m.ellipse((43, 15, 57, 30))
    m.polygon([(50, 29), (65, 49), (61, 74), (50, 89), (39, 74), (35, 49)])
    m.polygon([(50, 51), (57, 63), (50, 77), (43, 63)], 0)


def giant(m):
    m.polygon([(29, 83), (29, 66), (15, 52), (15, 38), (22, 34), (30, 41), (30, 23),
               (42, 18), (47, 22), (56, 17), (62, 22), (70, 21), (74, 29), (83, 30),
               (86, 52), (69, 68), (69, 83)])
    for x in (42, 55, 67):
        m.box((x, 24, x+4, 43), 1, 0)
    m.box((31, 70, 68, 76), 1, 0)


def goblin(m):
    m.polygon([(10, 28), (32, 37), (43, 22), (61, 25), (69, 39), (90, 27), (83, 56),
               (69, 61), (65, 77), (53, 89), (32, 69), (25, 57), (16, 52)])
    m.polygon([(29, 45), (48, 49), (45, 58), (32, 55)], 0)
    m.polygon([(59, 46), (74, 43), (71, 54), (61, 55)], 0)
    m.polygon([(45, 71), (64, 67), (57, 78)], 0)


def guard(m):
    m.polygon([(26, 45), (26, 29), (38, 19), (48, 29), (60, 19), (72, 29), (72, 45), (79, 45),
               (79, 59), (70, 59), (70, 85), (28, 85), (28, 59), (20, 59), (20, 45)])
    m.box((33, 52, 66, 59), 1, 0)
    m.box((45, 66, 55, 85), 4, 0)


def reaper(m):
    stroke(m, [(64, 89), (71, 29)], 11)
    m.polygon([(14, 60), (20, 39), (33, 23), (53, 16), (71, 17), (83, 26),
               (74, 35), (61, 33), (44, 38), (29, 47)])
    m.polygon([(67, 54), (84, 51), (79, 66), (65, 73), (72, 62)])


def imp(m):
    stroke(m, [(24, 84), (65, 32)], 9)
    m.polygon([(32, 29), (43, 20), (69, 25), (81, 39), (84, 55), (74, 50), (64, 38),
               (48, 34)])
    spark(m, 70, 69, 11)


def king(m):
    m.polygon([(12, 30), (29, 38), (38, 23), (50, 12), (62, 23), (71, 38),
               (88, 30), (77, 66), (23, 66)])
    m.polygon([(50, 30), (59, 43), (50, 56), (41, 43)], 0)
    m.box((21, 72, 79, 82), 3)


def knight(m):
    m.polygon([(18, 20), (82, 20), (82, 57), (70, 73), (50, 89), (30, 73), (18, 57)])
    m.polygon([(22, 29), (33, 24), (77, 64), (70, 72)], 0)
    m.polygon([(30, 55), (45, 68), (39, 73), (27, 62)], 0)


def lord(m):
    m.polygon([(24, 17), (76, 17), (76, 26), (69, 26), (69, 82), (50, 70),
               (31, 82), (31, 26), (24, 26)])
    m.polygon([(38, 38), (47, 43), (50, 34), (54, 43), (63, 38), (59, 54), (41, 54)], 0)


def maiden(m):
    m.polygon([(50, 13), (76, 28), (87, 57), (72, 82), (50, 89), (28, 82), (13, 57), (24, 28)])
    m.polygon([(50, 24), (67, 35), (75, 56), (65, 71), (50, 78), (35, 71), (25, 56), (33, 35)], 0)
    for x, y in ((50, 15), (77, 30), (80, 66), (50, 86), (20, 66), (23, 30)):
        stroke(m, [(50, 54), (x, y)], 6)
    m.polygon([(50, 35), (63, 54), (50, 72), (37, 54)])


def mistress(m):
    m.polygon([(50, 32), (34, 18), (17, 25), (12, 39), (25, 58), (50, 83), (76, 58),
               (88, 39), (83, 25), (66, 18)])
    m.polygon([(56, 29), (39, 48), (51, 52), (45, 71), (66, 47), (54, 43)], 0)
    m.polygon([(23, 65), (15, 82), (32, 77)])
    m.polygon([(77, 65), (85, 82), (68, 77)])


def monk(m):
    m.polygon([(43, 14), (57, 14), (59, 23), (70, 29), (75, 54), (80, 66), (87, 72),
               (87, 78), (13, 78), (13, 72), (20, 66), (25, 54), (30, 29), (41, 23)])
    m.box((25, 65, 75, 71), 2, 0)
    m.ellipse((43, 82, 57, 91))


def prince(m):
    m.polygon([(18, 51), (30, 55), (40, 46), (50, 54), (60, 46), (70, 55),
               (82, 51), (74, 75), (26, 75)])
    m.box((27, 81, 73, 88), 2)
    m.polygon([(44, 46), (48, 27), (68, 14), (66, 31), (54, 42)])


def royal_guard(m):
    m.polygon([(40, 37), (50, 13), (60, 37), (55, 48), (55, 87), (45, 87), (45, 48)])
    m.ellipse((22, 28, 78, 80))
    m.ellipse((31, 36, 69, 71), 0)
    m.box((46, 32, 54, 87), 1)
    m.polygon([(23, 48), (34, 55), (23, 62), (14, 55)])
    m.polygon([(77, 48), (86, 55), (77, 62), (66, 55)])


def salamander(m):
    m.polygon([(13, 62), (24, 40), (34, 40), (37, 27), (46, 36), (53, 18), (61, 36),
               (69, 21), (75, 39), (84, 36), (89, 50), (85, 61), (75, 68), (63, 65),
               (53, 81), (43, 80), (49, 67), (35, 61), (24, 71)])
    m.polygon([(12, 58), (21, 64), (26, 75), (41, 80), (35, 88), (20, 84), (14, 76)])
    m.ellipse((75, 44, 82, 51), 0)


def skeleton(m):
    m.box((45, 15, 55, 89), 3)
    for y, half in ((25, 33), (43, 28), (61, 21)):
        stroke(m, [(50-half, y-7), (54-half, y+2), (50, y+8),
                   (46+half, y+2), (50+half, y-7)], 8)
    m.polygon([(31, 78), (42, 73), (50, 82), (58, 73), (69, 78), (59, 90), (41, 90)])


def stone_knight(m):
    m.polygon([(20, 27), (36, 16), (67, 16), (80, 29), (80, 70), (71, 85), (29, 85), (20, 70)])
    m.box((28, 41, 72, 50), 2, 0)
    m.polygon([(50, 16), (55, 16), (46, 36), (59, 54), (49, 68), (54, 85),
               (47, 85), (43, 67), (49, 54), (39, 37)], 0)
    m.box((31, 65, 40, 74), 1, 0)
    m.box((61, 65, 70, 74), 1, 0)


def thief(m):
    m.ellipse((17, 16, 65, 64))
    m.ellipse((29, 28, 53, 52), 0)
    m.polygon([(52, 45), (86, 77), (76, 89), (68, 81), (76, 73), (71, 68),
               (62, 76), (54, 68), (59, 61), (44, 52)])


def troll(m):
    m.polygon([(13, 31), (75, 31), (87, 25), (85, 39), (64, 47), (57, 60), (68, 73),
               (76, 76), (76, 84), (22, 84), (22, 76), (33, 70), (38, 55), (19, 46)])
    m.box((26, 36, 59, 42), 2, 0)
    spark(m, 41, 18, 8)


def vampire(m):
    m.polygon([(15, 23), (37, 37), (50, 28), (63, 37), (85, 23), (80, 59), (66, 74),
               (59, 57), (51, 84), (42, 57), (35, 74), (20, 59)])
    m.polygon([(33, 44), (47, 48), (44, 55), (34, 51)], 0)
    m.polygon([(67, 44), (53, 48), (56, 55), (66, 51)], 0)


def warlock(m):
    m.polygon([(50, 12), (68, 37), (60, 52), (38, 52), (32, 40), (40, 24), (44, 39)])
    m.box((37, 55, 63, 78), 4)
    m.polygon([(28, 79), (72, 79), (81, 88), (19, 88)])
    m.box((53, 59, 58, 70), 2, 0)


def wizard(m):
    m.polygon([(12, 43), (32, 40), (50, 50), (68, 40), (88, 43), (88, 79), (68, 76),
               (50, 86), (32, 76), (12, 79)])
    stroke(m, [(50, 56), (50, 80)], 5, 0)
    stroke(m, [(21, 65), (31, 62), (42, 67)], 4, 0)
    stroke(m, [(58, 67), (69, 62), (79, 65)], 4, 0)
    spark(m, 50, 29, 15)


def avatar(m):
    m.polygon([(50, 12), (78, 24), (88, 50), (78, 76), (50, 88), (22, 76), (12, 50), (22, 24)])
    m.ellipse((22, 22, 78, 78), 0)
    spark(m, 50, 50, 29)
    m.ellipse((44, 44, 56, 56), 0)


def barbarian(m):
    m.box((44, 16, 56, 88), 3)
    m.polygon([(15, 25), (32, 20), (48, 33), (48, 49), (32, 59), (13, 53), (20, 39)])
    m.polygon([(85, 25), (68, 20), (52, 33), (52, 49), (68, 59), (87, 53), (80, 39)])
    m.box((43, 35, 57, 44), 2, 0)


def bird(m):
    m.polygon([(10, 19), (32, 29), (46, 48), (57, 38), (67, 34), (85, 40), (72, 47),
               (71, 58), (61, 71), (44, 79), (23, 87), (32, 68), (14, 49), (18, 43)])
    m.polygon([(20, 38), (39, 51), (37, 59), (24, 48)], 0)


def beetle(m):
    m.ellipse((25, 26, 75, 87))
    m.ellipse((37, 14, 63, 36))
    for side in (-1, 1):
        for y in (38, 56, 73):
            stroke(m, [(50 + side * 18, y), (50 + side * 34, y - 6)], 6)
    m.box((46, 38, 54, 84), 2, 0)
    m.box((32, 33, 68, 40), 2, 0)


def demonspawn(m):
    m.polygon([(19, 53), (31, 60), (43, 49), (54, 60), (66, 49), (81, 55),
               (78, 72), (65, 85), (50, 89), (35, 85), (22, 72)])
    m.polygon([(28, 49), (28, 23), (44, 38), (56, 38), (72, 23), (72, 47), (58, 48),
               (51, 42), (40, 50)])


def firefly_queen(m):
    m.polygon([(33, 22), (42, 24), (50, 12), (58, 24), (67, 22), (62, 37), (38, 37)])
    for side in (-1, 1):
        m.polygon([(50 + side * x, y) for x, y in ((9, 46), (33, 39), (40, 46), (32, 62), (27, 57), (19, 70))])
    m.ellipse((39, 43, 61, 70))
    m.polygon([(40, 66), (60, 66), (50, 88)])


def mother_chick(m):
    m.ellipse((17, 32, 68, 74))
    m.ellipse((51, 22, 77, 53))
    m.polygon([(20, 53), (11, 30), (28, 42), (37, 38), (43, 52)])
    m.polygon([(71, 32), (90, 38), (73, 46)])
    m.ellipse((60, 27, 68, 35), 0)
    m.ellipse((39, 69, 62, 88))
    stroke(m, [(31, 69), (27, 82), (20, 81)], 5)


def rogue(m):
    m.polygon([(12, 45), (24, 33), (51, 37), (76, 32), (88, 44), (78, 65), (54, 68),
               (48, 60), (40, 68), (23, 63)])
    m.polygon([(22, 44), (42, 48), (37, 56), (25, 53)], 0)
    m.polygon([(58, 48), (78, 44), (75, 54), (62, 56)], 0)
    m.polygon([(66, 69), (82, 77), (86, 90), (72, 82)])


def dragon(m):
    m.polygon([(19, 85), (18, 57), (23, 34), (37, 23), (51, 15), (48, 29), (64, 16),
               (62, 33), (75, 35), (88, 48), (84, 59), (62, 60), (53, 75), (48, 88)])
    m.polygon([(34, 45), (49, 40), (48, 48), (38, 51)], 0)
    m.polygon([(34, 59), (45, 55), (56, 61), (42, 70)], 0)


def druid(m):
    m.polygon([(16, 70), (20, 54), (35, 47), (32, 32), (48, 32), (52, 15), (69, 25),
               (78, 18), (82, 37), (73, 53), (62, 55), (65, 69), (50, 73), (41, 83), (21, 78)])
    stroke(m, [(33, 69), (65, 38)], 5, 0)
    stroke(m, [(20, 87), (33, 69)], 7)


def floating_spirit(m):
    m.ellipse((21, 15, 77, 74))
    m.polygon([(37, 62), (62, 62), (54, 78), (47, 91), (23, 86), (37, 79)])
    m.ellipse((33, 37, 43, 47), 0)
    m.ellipse((53, 37, 63, 47), 0)
    spark(m, 84, 67, 9)


def fly(m):
    m.polygon([(40, 47), (19, 41), (13, 22), (28, 17), (47, 30), (50, 46)])
    m.polygon([(60, 47), (81, 41), (87, 22), (72, 17), (53, 30), (50, 46)])
    m.ellipse((43, 47, 57, 83))
    m.box((38, 51, 62, 64), 3)
    m.box((43, 67, 57, 71), 1, 0)


def ghost(m):
    m.polygon([(17, 83), (24, 53), (28, 31), (39, 19), (52, 16), (65, 24), (73, 40),
               (75, 62), (86, 83), (69, 77), (62, 88), (50, 80), (39, 88), (30, 78)])
    m.ellipse((35, 40, 46, 55), 0)
    m.ellipse((56, 40, 67, 55), 0)
    m.ellipse((46, 58, 56, 68), 0)


def hell_hound(m):
    m.polygon([(14, 68), (26, 40), (29, 18), (47, 33), (64, 26), (64, 45),
               (74, 46), (89, 59), (81, 73), (72, 72), (75, 82), (62, 79), (53, 68), (43, 87)])
    m.polygon([(40, 46), (60, 46), (53, 55), (44, 55)], 0)
    m.polygon([(61, 62), (84, 59), (78, 64), (64, 67)], 0)


def orc(m):
    m.polygon([(15, 44), (22, 28), (35, 23), (66, 23), (80, 28), (86, 46), (79, 76),
               (65, 87), (34, 87), (21, 75)])
    m.polygon([(28, 42), (71, 42), (65, 49), (52, 52), (36, 49)], 0)
    m.polygon([(25, 61), (43, 71), (57, 71), (73, 61), (68, 77), (34, 77)], 0)
    m.polygon([(35, 74), (34, 58), (42, 72)])
    m.polygon([(58, 72), (66, 57), (65, 74)])


def phalanx(m):
    m.polygon([(23, 40), (40, 32), (60, 32), (77, 40), (66, 68), (50, 81), (34, 68)])
    m.polygon([(16, 19), (31, 25), (34, 39), (21, 55), (11, 49), (22, 38), (11, 32)])
    m.polygon([(84, 19), (69, 25), (66, 39), (79, 55), (89, 49), (78, 38), (89, 32)])
    m.polygon([(50, 43), (60, 55), (50, 69), (40, 55)], 0)


def samurai(m):
    m.polygon([(12, 66), (23, 53), (30, 31), (43, 24), (57, 24), (70, 31), (77, 53),
               (88, 66), (76, 77), (64, 77), (50, 68), (36, 77), (24, 77)])
    m.polygon([(31, 20), (43, 21), (50, 14), (57, 21), (69, 20), (61, 35), (39, 35)])
    m.box((29, 52, 71, 60), 2, 0)
    m.polygon([(41, 70), (50, 75), (59, 70), (62, 84), (38, 84)])


def scavenger_eye(m):
    m.ellipse((21, 16, 79, 75))
    m.ellipse((29, 25, 71, 67), 0)
    m.ellipse((39, 32, 63, 59))
    m.ellipse((43, 36, 50, 44), 0)
    m.polygon([(29, 61), (68, 66), (58, 83), (40, 88), (29, 78)])


def scavenger_nerve(m):
    stroke(m, [(23, 86), (39, 71), (45, 55), (49, 37), (63, 30), (77, 26)], 13)
    m.ellipse((65, 14, 84, 34))
    stroke(m, [(46, 57), (64, 56), (79, 47)], 7)
    stroke(m, [(38, 70), (56, 74), (68, 79)], 7)
    m.ellipse((20, 77, 32, 89))


def spider(m):
    m.ellipse((34, 23, 66, 62))
    m.ellipse((38, 55, 62, 78))
    for side in (-1, 1):
        for y, foot in ((44, 24), (50, 48), (58, 67), (64, 82)):
            stroke(m, [(50 + side * 9, y), (50 + side * 26, foot - 8), (50 + side * 38, foot)], 6)
    m.ellipse((45, 33, 55, 47), 0)


def spiderling(m):
    m.ellipse((34, 36, 66, 67))
    m.ellipse((42, 61, 58, 77))
    for side in (-1, 1):
        stroke(m, [(50 + side * 9, 46), (50 + side * 24, 28), (50 + side * 34, 35)], 8)
        stroke(m, [(50 + side * 10, 60), (50 + side * 26, 64), (50 + side * 33, 79)], 7)
    spark(m, 50, 20, 9)
    m.box((44, 48, 56, 54), 2, 0)


def tentacle(m):
    stroke(m, [(28, 85), (42, 78), (54, 65), (54, 49), (43, 31), (50, 21), (72, 23), (78, 38)], 17)
    m.ellipse((70, 32, 82, 43))
    m.ellipse((47, 48, 57, 57), 0)
    m.ellipse((45, 61, 55, 69), 0)
    m.ellipse((34, 72, 43, 81), 0)


def time_mage(m):
    m.box((24, 15, 76, 25), 2)
    m.box((24, 75, 76, 85), 2)
    m.polygon([(32, 22), (68, 22), (65, 36), (54, 50), (65, 65), (68, 77),
               (32, 77), (35, 65), (46, 50), (35, 36)])
    m.polygon([(39, 29), (61, 29), (50, 43)], 0)
    m.polygon([(37, 69), (50, 56), (63, 69), (63, 72), (37, 72)], 0)


def torturer(m):
    stroke(m, [(24, 83), (50, 56), (65, 41), (70, 25)], 8)
    m.polygon([(49, 40), (65, 25), (83, 17), (85, 31), (76, 50), (60, 61)])
    m.polygon([(60, 49), (72, 33), (76, 30), (70, 46), (64, 53)], 0)
    m.polygon([(18, 69), (29, 67), (37, 74), (31, 86), (19, 88), (13, 80)])


def tunneller(m):
    m.polygon([(16, 84), (16, 48), (22, 34), (35, 23), (50, 18), (65, 23), (78, 34),
               (84, 48), (84, 84), (72, 84), (72, 49), (65, 38), (50, 32), (35, 38),
               (28, 49), (28, 84)])
    stroke(m, [(43, 83), (58, 52)], 8)
    m.polygon([(40, 47), (58, 48), (68, 60), (57, 63), (50, 56), (37, 54)])


def witch(m):
    m.polygon([(13, 65), (23, 57), (32, 33), (51, 15), (72, 23), (64, 34), (69, 55),
               (88, 63), (89, 72), (63, 79), (35, 77), (11, 74)])
    m.polygon([(31, 55), (65, 50), (69, 57), (30, 64)], 0)
    spark(m, 77, 29, 9)


def cultist_assassin(m):
    m.polygon([(11, 75), (21, 49), (32, 29), (49, 16), (67, 29), (78, 53), (64, 57),
               (54, 47), (42, 47), (38, 63), (30, 72), (48, 80), (33, 87)])
    stroke(m, [(45, 88), (75, 56)], 8)
    m.polygon([(69, 57), (87, 39), (87, 58), (78, 69)])


def acolyte(m):
    m.polygon([(50, 16), (69, 30), (83, 73), (67, 87), (33, 87), (17, 73), (31, 30)])
    m.polygon([(50, 31), (63, 48), (62, 63), (50, 74), (38, 63), (37, 48)], 0)
    m.ellipse((44, 46, 56, 60))
    m.box((44, 80, 56, 88), 1, 0)


def executioner(m):
    stroke(m, [(63, 14), (43, 88)], 10)
    m.polygon([(14, 29), (30, 20), (58, 26), (68, 44), (48, 50), (29, 64), (14, 59)])
    m.polygon([(22, 35), (33, 29), (53, 31), (50, 37), (34, 37), (24, 43)], 0)


def mercenary(m):
    m.ellipse((13, 42, 63, 89))
    m.ellipse((23, 52, 53, 80), 0)
    m.polygon([(39, 56), (45, 66), (38, 75), (31, 66)])
    m.polygon([(55, 38), (75, 17), (87, 16), (85, 30), (66, 55), (58, 52)])
    stroke(m, [(53, 39), (67, 54)], 6)


def cultist_necromancer(m):
    m.polygon([(50, 14), (64, 23), (70, 37), (63, 51), (58, 51), (58, 88), (42, 88),
               (42, 52), (36, 51), (30, 37), (36, 23)])
    m.ellipse((38, 29, 47, 41), 0)
    m.ellipse((53, 29, 62, 41), 0)
    m.box((23, 57, 77, 65), 3)
    m.box((36, 72, 63, 79), 3)


def cultist_zombie(m):
    m.polygon([(22, 34), (38, 19), (66, 20), (81, 33), (77, 67), (64, 70), (60, 86),
               (38, 86), (35, 73), (24, 67)])
    m.polygon([(30, 45), (47, 43), (45, 55), (32, 56)], 0)
    m.ellipse((58, 48, 69, 59), 0)
    stroke(m, [(41, 70), (64, 66)], 5, 0)
    stroke(m, [(58, 63), (61, 72)], 5, 0)


def plague_doctor(m):
    m.polygon([(12, 37), (33, 30), (34, 20), (65, 20), (71, 31), (87, 33), (87, 41), (12, 44)])
    m.polygon([(35, 47), (73, 43), (82, 65), (60, 86), (45, 77), (54, 66), (30, 62)])
    m.ellipse((44, 49, 57, 60), 0)
    m.polygon([(57, 69), (75, 59), (70, 72), (64, 76)], 0)


def servant(m):
    m.polygon([(19, 79), (29, 37), (49, 14), (62, 28), (76, 44), (81, 79), (65, 88), (36, 88)])
    m.polygon([(36, 50), (49, 36), (62, 50), (57, 74), (42, 74)], 0)
    m.box((42, 60, 57, 65), 2)
    m.ellipse((46, 54, 54, 62))


def slave(m):
    m.ellipse((14, 46, 58, 88))
    m.ellipse((23, 55, 49, 78), 0)
    m.ellipse((44, 13, 89, 55))
    m.ellipse((54, 22, 80, 46), 0)
    m.polygon([(32, 45), (61, 36), (68, 51), (58, 62), (40, 65)], 0)
    m.polygon([(32, 27), (42, 36), (34, 42), (24, 34)])
    m.polygon([(67, 62), (80, 76), (74, 83), (62, 71)])


def tyrant(m):
    m.polygon([(14, 27), (27, 35), (31, 17), (50, 30), (69, 17), (73, 35), (86, 27),
               (80, 65), (69, 71), (31, 71), (20, 65)])
    m.polygon([(50, 39), (60, 52), (50, 63), (40, 52)], 0)
    m.ellipse((37, 69, 63, 89))
    m.ellipse((44, 75, 56, 83), 0)


def vixen(m):
    m.polygon([(13, 19), (38, 31), (51, 25), (61, 31), (84, 17), (86, 50), (76, 64),
               (62, 71), (51, 87), (37, 69), (21, 58)])
    m.polygon([(25, 50), (43, 54), (44, 63), (30, 59)], 0)
    m.polygon([(59, 54), (78, 48), (73, 60), (58, 64)], 0)
    m.ellipse((46, 71, 56, 78), 0)


def cultist_warlock(m):
    m.polygon([(18, 81), (26, 63), (40, 53), (49, 64), (59, 56), (69, 62), (84, 52),
               (83, 70), (71, 83), (47, 90)])
    m.ellipse((31, 17, 70, 54))
    m.ellipse((41, 24, 63, 44), 0)
    spark(m, 50, 33, 10)


def cultist_witch(m):
    m.polygon([(18, 44), (82, 44), (78, 54), (73, 72), (60, 84), (40, 84), (27, 72), (22, 54)])
    m.box((30, 48, 70, 54), 3, 0)
    m.polygon([(41, 37), (30, 28), (37, 16), (48, 18), (45, 28), (52, 34)])
    spark(m, 68, 24, 10)
    m.box((32, 83, 68, 89), 3)


def grimalkin(m):
    m.polygon([(20, 22), (36, 31), (48, 29), (58, 19), (60, 51), (53, 60), (50, 68),
               (58, 82), (46, 88), (24, 88), (29, 70), (32, 62), (22, 55)])
    m.polygon([(28, 45), (40, 49), (36, 55), (29, 52)], 0)
    stroke(m, [(48, 83), (64, 82), (77, 74), (81, 62), (74, 51), (67, 54)], 8)


def archon(m):
    m.polygon([(50, 12), (61, 33), (78, 51), (61, 68), (50, 89), (39, 68), (22, 51), (39, 33)])
    m.polygon([(50, 33), (61, 51), (50, 68), (39, 51)], 0)
    m.polygon([(14, 57), (24, 30), (34, 26), (26, 43), (23, 62)])
    m.polygon([(86, 57), (76, 30), (66, 26), (74, 43), (77, 62)])


def augre(m):
    m.polygon([(12, 57), (19, 35), (36, 25), (53, 29), (65, 41), (76, 37), (89, 22),
               (83, 49), (77, 60), (67, 66), (67, 82), (49, 78), (43, 65), (33, 79), (15, 79)])
    m.ellipse((27, 37, 49, 61), 0)
    m.ellipse((33, 43, 44, 55))
    m.ellipse((55, 42, 64, 50), 0)


def bafu(m):
    m.polygon([(12, 56), (18, 26), (34, 40), (47, 43), (50, 35), (54, 43), (66, 40),
               (82, 26), (88, 56), (82, 76), (73, 62), (66, 65), (58, 69), (50, 84),
               (42, 69), (34, 65), (27, 62), (18, 76)])
    m.polygon([(26, 44), (43, 53), (39, 60), (28, 53)], 0)
    m.polygon([(74, 44), (57, 53), (61, 60), (72, 53)], 0)


def banshee(m):
    m.polygon([(14, 72), (17, 43), (28, 21), (47, 16), (61, 33), (53, 54), (61, 69),
               (45, 85), (36, 76), (26, 86)])
    m.ellipse((35, 43, 48, 68), 0)
    stroke(m, [(66, 39), (74, 47), (74, 59), (66, 68)], 7)
    stroke(m, [(76, 28), (88, 44), (88, 63), (79, 76)], 7)


def bard(m):
    m.ellipse((20, 47, 64, 90))
    m.ellipse((28, 42, 57, 72))
    m.polygon([(44, 57), (68, 24), (72, 16), (88, 17), (87, 29), (77, 33), (55, 65)])
    m.ellipse((37, 58, 50, 73), 0)
    m.box((30, 76, 46, 81), 1, 0)


def beastmaster(m):
    m.ellipse((26, 56, 74, 85))
    m.polygon([(27, 73), (32, 60), (44, 54), (50, 46), (56, 54), (68, 60), (73, 73)])
    for box in ((12, 39, 29, 56), (29, 22, 45, 44), (55, 22, 71, 44), (71, 39, 88, 56)):
        m.ellipse(box)
    m.polygon([(45, 69), (56, 69), (51, 78)], 0)


def behemoth(m):
    m.polygon([(16, 56), (26, 29), (40, 22), (60, 22), (74, 29), (84, 56), (74, 71), (64, 81),
               (36, 81), (26, 71)])
    m.polygon([(17, 52), (26, 68), (39, 76), (28, 87), (15, 79), (11, 65)])
    m.polygon([(83, 52), (74, 68), (61, 76), (72, 87), (85, 79), (89, 65)])
    m.box((31, 43, 69, 50), 2, 0)
    m.ellipse((42, 58, 58, 70), 0)


def chunder(m):
    m.polygon([(16, 57), (28, 35), (40, 34), (53, 23), (77, 32), (87, 50), (85, 70),
               (72, 80), (62, 72), (52, 80), (38, 73), (27, 82), (17, 71)])
    m.ellipse((36, 47, 46, 58), 0)
    m.ellipse((59, 44, 70, 55), 0)
    m.polygon([(30, 62), (52, 59), (71, 63), (58, 69), (39, 68)], 0)
    m.ellipse((54, 78, 63, 91))


def colossus(m):
    m.polygon([(29, 13), (71, 13), (68, 69), (78, 82), (78, 89), (22, 89), (22, 82), (32, 69)])
    m.polygon([(36, 31), (50, 21), (65, 31), (50, 42)], 0)
    m.box((44, 49, 56, 71), 2, 0)
    m.polygon([(17, 44), (26, 50), (17, 63), (12, 56)])
    m.polygon([(83, 44), (74, 50), (83, 63), (88, 56)])


def crackpot(m):
    m.polygon([(29, 20), (48, 20), (47, 38), (62, 56), (65, 79), (58, 87), (20, 87),
               (13, 80), (18, 58), (30, 39)])
    m.polygon([(27, 61), (49, 54), (45, 66), (52, 75), (35, 78), (41, 68)], 0)
    spark(m, 72, 37, 16)
    spark(m, 80, 66, 9)


def wfto_cultist(m):
    m.polygon([(50, 12), (76, 33), (85, 72), (64, 86), (36, 86), (15, 72), (24, 33)])
    m.polygon([(26, 59), (50, 40), (74, 59), (50, 72)], 0)
    m.polygon([(50, 45), (59, 58), (50, 68), (41, 58)])
    m.box((45, 22, 55, 37), 2, 0)


def emberling(m):
    m.polygon([(21, 66), (19, 51), (31, 33), (39, 46), (49, 16), (67, 32), (80, 53),
               (78, 70), (65, 84), (47, 89), (31, 81)])
    m.polygon([(36, 68), (48, 50), (58, 59), (67, 72), (58, 80), (45, 82)], 0)


def ember_demon(m):
    m.polygon([(14, 18), (31, 37), (41, 33), (50, 42), (59, 33), (69, 37), (86, 18),
               (83, 51), (73, 58), (69, 73), (50, 89), (31, 73), (27, 58), (17, 51)])
    m.polygon([(30, 50), (45, 56), (42, 62), (31, 59)], 0)
    m.polygon([(70, 50), (55, 56), (58, 62), (69, 59)], 0)
    m.polygon([(50, 66), (56, 74), (50, 80), (44, 74)], 0)


def eternal(m):
    m.polygon([(21, 30), (34, 16), (66, 16), (79, 30), (87, 54), (79, 78), (63, 88),
               (37, 88), (21, 78), (13, 54)])
    m.box((27, 31, 73, 38), 3, 0)
    m.box((34, 64, 66, 72), 2, 0)
    m.polygon([(26, 53), (37, 45), (50, 54), (63, 45), (74, 53), (63, 59), (50, 54), (37, 59)], 0)


def firebreather(m):
    m.polygon([(13, 74), (15, 45), (22, 25), (41, 16), (51, 28), (56, 40), (47, 49),
               (55, 53), (55, 64), (42, 68), (35, 85)])
    m.polygon([(59, 46), (76, 41), (72, 30), (86, 39), (89, 48), (82, 59), (69, 63), (60, 54)])
    m.box((33, 36, 44, 42), 2, 0)
    spark(m, 77, 74, 8)


def frostling(m):
    m.polygon([(50, 14), (72, 41), (70, 62), (50, 87), (30, 62), (28, 41)])
    m.polygon([(50, 33), (60, 49), (50, 63), (40, 49)], 0)
    spark(m, 21, 29, 9)
    spark(m, 79, 72, 9)


def frost_weaver(m):
    for points in ([(50, 13), (50, 87)], [(17, 31), (83, 69)], [(17, 69), (83, 31)]):
        stroke(m, points, 8)
    for points in ([(40, 23), (50, 33), (60, 23)], [(40, 77), (50, 67), (60, 77)],
                   [(24, 23), (27, 38), (15, 42)], [(76, 77), (73, 62), (85, 58)],
                   [(15, 58), (27, 62), (24, 77)], [(85, 42), (73, 38), (76, 23)]):
        stroke(m, points, 6)
    m.ellipse((42, 41, 58, 59))


def ghoul(m):
    m.polygon([(16, 31), (22, 45), (41, 53), (60, 55), (79, 44), (84, 30),
               (87, 58), (74, 76), (51, 88), (30, 79), (15, 61)])
    for x, y in ((31, 47), (48, 55), (65, 51)):
        m.polygon([(x - 6, y), (x + 7, y), (x, y + 19)])
    m.polygon([(27, 37), (39, 20), (52, 26), (42, 40)])
    m.polygon([(58, 38), (69, 20), (77, 30), (70, 42)])


def huntress(m):
    m.ellipse((16, 17, 82, 83))
    m.ellipse((27, 10, 85, 66), 0)
    stroke(m, [(31, 86), (73, 35)], 8)
    m.polygon([(68, 35), (82, 18), (85, 41), (75, 45)])


def inquisitor(m):
    m.box((46, 15, 54, 86), 2)
    stroke(m, [(17, 33), (50, 24), (83, 33)], 7)
    for x in (25, 75):
        stroke(m, [(x - 9, 55), (x, 36), (x + 9, 55)], 4)
        m.polygon([(x - 13, 56), (x + 13, 56), (x + 10, 63), (x, 69), (x - 10, 63)])
    m.box((33, 79, 67, 87), 2)


def juggernaut(m):
    m.polygon([(12, 33), (25, 31), (32, 20), (68, 20), (75, 31), (88, 33), (85, 70),
               (77, 81), (23, 81), (15, 70)])
    m.box((32, 38, 68, 49), 3, 0)
    for x in (34, 50, 66):
        m.ellipse((x - 4, 61, x + 4, 69), 0)


def matriarch(m):
    m.polygon([(15, 33), (26, 25), (35, 33), (40, 18), (50, 13), (60, 18), (65, 33),
               (74, 25), (85, 33), (82, 58), (69, 70), (50, 79), (31, 70), (18, 58)])
    m.polygon([(50, 34), (61, 52), (50, 68), (39, 52)], 0)
    m.ellipse((45, 45, 55, 58))
    m.box((32, 81, 68, 88), 3)


def wfto_necromancer(m):
    m.ellipse((13, 14, 79, 79))
    m.ellipse((27, 13, 79, 64), 0)
    stroke(m, [(52, 87), (70, 44)], 11)
    m.polygon([(58, 37), (65, 24), (78, 23), (86, 35), (81, 49), (62, 48)])
    m.ellipse((65, 32, 72, 40), 0)
    m.ellipse((75, 32, 82, 40), 0)


def oculus(m):
    m.polygon([(10, 52), (25, 34), (50, 24), (75, 34), (90, 52), (75, 69), (50, 78), (25, 68)])
    m.ellipse((33, 34, 67, 69), 0)
    m.ellipse((42, 43, 58, 61))
    m.box((47, 13, 53, 22), 2)
    m.box((47, 80, 53, 89), 2)


def priestess(m):
    m.polygon([(19, 39), (81, 39), (74, 58), (61, 66), (56, 66), (56, 81), (69, 81),
               (75, 89), (25, 89), (31, 81), (44, 81), (44, 66), (39, 66), (26, 58)])
    m.box((31, 47, 69, 54), 3, 0)
    spark(m, 50, 23, 13)


def revenant(m):
    m.polygon([(26, 86), (26, 33), (38, 20), (62, 20), (74, 33), (74, 86)])
    m.polygon([(56, 20), (64, 36), (53, 43), (65, 58), (51, 73), (57, 86), (43, 86),
               (40, 72), (51, 57), (40, 42), (52, 34), (46, 20)], 0)
    m.polygon([(12, 63), (28, 58), (28, 76), (12, 78)])
    m.polygon([(88, 63), (72, 58), (72, 76), (88, 78)])


def shadow(m):
    m.polygon([(12, 71), (21, 48), (35, 25), (55, 16), (74, 23), (88, 45), (78, 53),
               (65, 47), (64, 64), (54, 74), (39, 77), (22, 89), (27, 70)])
    m.polygon([(38, 44), (48, 47), (46, 54), (36, 52)], 0)
    m.polygon([(54, 47), (65, 45), (64, 53), (56, 55)], 0)
    m.polygon([(70, 72), (87, 63), (79, 79), (65, 88), (56, 86)])


def skarg(m):
    m.polygon([(28, 55), (39, 45), (61, 45), (73, 55), (70, 70), (50, 80), (30, 70)])
    m.polygon([(14, 31), (30, 30), (38, 52), (24, 60), (13, 51), (23, 47)])
    m.polygon([(86, 31), (70, 30), (62, 52), (76, 60), (87, 51), (77, 47)])
    stroke(m, [(50, 46), (52, 32), (58, 22), (72, 17), (81, 21)], 8)
    m.polygon([(78, 13), (91, 23), (78, 28)])
    m.box((42, 55, 58, 62), 2, 0)


def sparkling(m):
    spark(m, 50, 51, 27)
    spark(m, 24, 30, 12)
    spark(m, 78, 26, 10)
    spark(m, 76, 74, 13)
    spark(m, 26, 77, 9)


def thunderling(m):
    m.polygon([(50, 13), (78, 13), (62, 39), (83, 39), (39, 89), (47, 57), (21, 57)])
    m.polygon([(12, 38), (26, 21), (32, 22), (23, 43)])
    m.polygon([(78, 62), (86, 62), (76, 81), (69, 79)])


def warden(m):
    m.polygon([(21, 23), (79, 23), (84, 44), (78, 69), (50, 88), (22, 69), (16, 44)])
    m.box((28, 34, 72, 62), 2, 0)
    for x in (34, 47, 60):
        m.box((x, 33, x + 6, 65), 1)
    m.box((24, 46, 76, 53), 1)


def witch_doctor(m):
    m.polygon([(16, 51), (26, 28), (44, 18), (51, 25), (59, 18), (74, 29), (84, 51),
               (74, 72), (60, 83), (40, 83), (26, 72)])
    m.polygon([(27, 45), (45, 48), (40, 58), (28, 56)], 0)
    m.polygon([(73, 45), (55, 48), (60, 58), (72, 56)], 0)
    for x in (42, 50, 58):
        m.box((x - 2, 66, x + 2, 79), 1, 0)
    spark(m, 50, 33, 8)


def wraith(m):
    m.polygon([(15, 86), (24, 62), (23, 42), (35, 23), (52, 16), (68, 20), (83, 35),
               (86, 52), (73, 66), (62, 60), (69, 44), (63, 37), (53, 40), (48, 55),
               (47, 72), (36, 84)])
    m.polygon([(34, 42), (47, 39), (43, 51), (35, 50)], 0)
    m.polygon([(49, 78), (63, 70), (73, 70), (65, 83), (51, 89)])


ADDITIONAL_GLYPHS = (
    ("AVATAR", "Avatar", avatar, GOLD),
    ("BARBARIAN", "Barbarian", barbarian, EMBER),
    ("BIRD", "Bird", bird, GOLD),
    ("BUG", "Beetle", beetle, GLASS),
    ("DEMONSPAWN", "Demon Spawn", demonspawn, EMBER),
    ("DK2_FIREFLYQUEEN", "Firefly Queen", firefly_queen, GOLD),
    ("DK2_MOTHERCHICK", "Mother Chick", mother_chick, GOLD),
    ("DK2_ROGUE", "Rogue", rogue, STONE),
    ("DRAGON", "Dragon", dragon, GOLD),
    ("DRUID", "Druid", druid, GLASS),
    ("FLOATING_SPIRIT", "Floating Spirit", floating_spirit, VIOLET),
    ("FLY", "Fly", fly, STONE),
    ("GHOST", "Ghost", ghost, STONE),
    ("HELL_HOUND", "Hell Hound", hell_hound, EMBER),
    ("ORC", "Orc", orc, GLASS),
    ("PHALANX", "Phalanx", phalanx, CINDER),
    ("SAMURAI", "Samurai", samurai, GOLD),
    ("SCAVENGER_EYE", "Scavenger Eye", scavenger_eye, EMBER),
    ("SCAVENGER_NERVE", "Scavenger Nerve", scavenger_nerve, EMBER),
    ("SPIDER", "Spider", spider, GOLD),
    ("SPIDERLING", "Spiderling", spiderling, CINDER),
    ("TENTACLE", "Tentacle", tentacle, GLASS),
    ("TIME_MAGE", "Time Mage", time_mage, GOLD),
    ("TORTURER", "Torturer", torturer, EMBER),
    ("TUNNELLER", "Tunneller", tunneller, GOLD),
    ("WITCH", "Witch", witch, VIOLET),
    ("AASSASSIN", "Assassin", cultist_assassin, CINDER),
    ("ACOLYTE", "Acolyte", acolyte, EMBER),
    ("AEXECUTIONER", "Executioner", executioner, STONE),
    ("AMERCENARY", "Mercenary", mercenary, GOLD),
    ("ANECROMANCER", "Cultist Necromancer", cultist_necromancer, CINDER),
    ("ANECROMANCERZOMBIE", "Zombie", cultist_zombie, GLASS),
    ("APLAGUEDOCTOR", "Plague Doctor", plague_doctor, STONE),
    ("ASERVANT", "Servant", servant, GOLD),
    ("ASLAVE", "Slave", slave, STONE),
    ("ATYRANT", "Tyrant", tyrant, CINDER),
    ("AVIXEN", "Vixen", vixen, CINDER),
    ("AWARLOCK", "Cultist Warlock", cultist_warlock, VIOLET),
    ("AWITCH", "Cultist Witch", cultist_witch, VIOLET),
    ("AWITCHCAT", "Grimalkin", grimalkin, CINDER),
    ("WFTO_ARCHON", "Archon", archon, FROST),
    ("WFTO_AUGRE", "Augre", augre, GOLD),
    ("WFTO_BAFU", "Bafu", bafu, STONE),
    ("WFTO_BANSHEE", "Banshee", banshee, FROST),
    ("WFTO_BARD", "Bard", bard, GOLD),
    ("WFTO_BEASTMASTER", "Beastmaster", beastmaster, GOLD),
    ("WFTO_BEHEMOTH", "Behemoth", behemoth, CINDER),
    ("WFTO_CHUNDER", "Chunder", chunder, GLASS),
    ("WFTO_COLOSSUS", "Colossus", colossus, GOLD),
    ("WFTO_CRACKPOT", "Crackpot", crackpot, EMBER),
    ("WFTO_CULTIST", "Cultist", wfto_cultist, EMBER),
    ("WFTO_EMBER_DEMON", "Ember Demon", ember_demon, CINDER),
    ("WFTO_EMBERLING", "Emberling", emberling, EMBER),
    ("WFTO_ETERNAL", "Eternal", eternal, STONE),
    ("WFTO_FIREBREATHER", "Firebreather", firebreather, EMBER),
    ("WFTO_FROST_WEAVER", "Frost Weaver", frost_weaver, FROST),
    ("WFTO_FROSTLING", "Frostling", frostling, FROST),
    ("WFTO_GHOUL", "Ghoul", ghoul, GLASS),
    ("WFTO_HUNTRESS", "Huntress", huntress, STONE),
    ("WFTO_INQUISITOR", "Inquisitor", inquisitor, GOLD),
    ("WFTO_JUGGERNAUT", "Juggernaut", juggernaut, VIOLET),
    ("WFTO_MATRIARCH", "Matriarch", matriarch, GOLD),
    ("WFTO_NECROMANCER", "Necromancer", wfto_necromancer, GLASS),
    ("WFTO_OCULUS", "Oculus", oculus, VIOLET),
    ("WFTO_PRIESTESS", "Priestess", priestess, GOLD),
    ("WFTO_REVENANT", "Revenant", revenant, GLASS),
    ("WFTO_SHADOW", "Shadow", shadow, VIOLET),
    ("WFTO_SKARG", "Skarg", skarg, GOLD),
    ("WFTO_SPARKLING", "Sparkling", sparkling, VIOLET),
    ("WFTO_THUNDERLING", "Thunderling", thunderling, FROST),
    ("WFTO_WARDEN", "Warden", warden, GOLD),
    ("WFTO_WITCH_DOCTOR", "Witch Doctor", witch_doctor, GOLD),
    ("WFTO_WRAITH", "Wraith", wraith, VIOLET),
)


# A missing model code marks a gallery emblem without a separate playable creature.
GLYPHS = (
    ("BILE_DEMON", "Bile Demon", bile_demon, GLASS),
    ("DK2_BLACKKNIGHT", "Black Knight", black_knight, GOLD),
    ("DK2_DARKANGEL", "Dark Angel", dark_angel, VIOLET),
    ("DK2_DARKELF", "Dark Elf", dark_elf, GOLD),
    ("DWARFA", "Dwarf", dwarf, GOLD),
    ("ARCHER", "Archer", archer, GOLD),
    ("FAIRY", "Fairy", fairy, GOLD),
    ("DK2_FIREFLY", "Firefly", firefly, GLASS),
    ("GIANT", "Giant", giant, GOLD),
    ("DK2_GOBLIN", "Goblin", goblin, GLASS),
    ("HORNY", "Horned Reaper", reaper, EMBER),
    ("IMP", "Imp", imp, GOLD),
    ("KNIGHT", "Knight", knight, GOLD),
    ("MAIDEN", "Maiden", maiden, GOLD),
    ("DARK_MISTRESS", "Dark Mistress", mistress, EMBER),
    ("MONK", "Monk", monk, GOLD),
    ("DK2_SALAMANDER", "Salamander", salamander, EMBER),
    ("SKELETON", "Skeleton", skeleton, STONE),
    ("WFTO_STONE_KNIGHT", "Stone Knight", stone_knight, STONE),
    ("THIEF", "Thief", thief, GOLD),
    ("TROLL", "Troll", troll, GOLD),
    ("VAMPIRE", "Vampire", vampire, EMBER),
    ("SORCEROR", "Warlock", warlock, VIOLET),
    ("WIZARD", "Wizard", wizard, GOLD),
    *ADDITIONAL_GLYPHS,
    (None, "Guard", guard, GOLD),
    (None, "King", king, GOLD),
    (None, "Lord of the Land", lord, GOLD),
    (None, "Prince", prince, GOLD),
    (None, "Royal Guard", royal_guard, GOLD),
)


def draw_glyph(draw_mark, palette):
    mask = Mask()
    draw_mark(mask)
    image = Image.new("RGBA", (DRAW_SIZE, DRAW_SIZE))
    shade(image, mask.image, palette)
    return image
