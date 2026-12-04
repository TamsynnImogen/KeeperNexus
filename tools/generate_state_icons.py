#!/usr/bin/env python3
"""Draw the creature thought-bubble emblems (GUI button sprites 50-69) in the Keeper Nexus style.

States that happen in a room reuse that room's emblem; combat, pay and food reuse the notification
emblems, and Call to Arms reuses its spell, so a creature's bubble matches the rest of the sidebar.
"""

from pathlib import Path

from PIL import Image

from generate_sidebar_icons import DRAW_SIZE, EMBER, GOLD, SIZE, Mask, shade
from generate_room_icons import BLUE, BRONZE, FIRE, IVORY, RED, VIOLET, WOOD, layer
import generate_room_icons as rooms
import generate_notification_icons as notes
import generate_spell_icons as spells

NIGHT = ((196, 206, 246), (104, 116, 196), (46, 52, 110))
BLOOD = ((240, 120, 110), (176, 34, 40), (92, 14, 22))
BONE = ((246, 238, 214), (204, 190, 156), (128, 110, 84))


def retreat(image):
    layer(image, WOOD, boxes=(((26, 8, 33, 62), 2),))
    layer(image, IVORY, polygons=([(33, 12), (52, 8), (70, 14), (86, 10), (82, 26), (86, 42), (68, 46), (50, 40), (33, 44)],))
    layer(image, GOLD, polygons=([(10, 76), (32, 58), (32, 70), (88, 70), (88, 82), (32, 82), (32, 94)],))


def sleep(image):
    moon = Mask()
    moon.ellipse((10, 24, 70, 84))
    moon.ellipse((26, 14, 86, 74), 0)
    shade(image, moon.image, NIGHT)
    for x, y, s in ((58, 22, 14), (74, 44, 10), (84, 62, 7)):
        layer(image, IVORY, polygons=([(x, y), (x + s, y), (x + s, y + s * 0.25), (x + s * 0.3, y + s * 0.8),
                                       (x + s, y + s * 0.8), (x + s, y + s), (x, y + s), (x, y + s * 0.75),
                                       (x + s * 0.7, y + s * 0.2), (x, y + s * 0.2)],))


def angry(image):
    layer(image, RED, ellipses=((14, 14, 86, 86),))
    layer(image, IVORY, polygons=([(26, 36), (46, 46), (44, 52), (26, 44)], [(74, 36), (54, 46), (56, 52), (74, 44)]))
    layer(image, BRONZE, ellipses=((34, 46, 44, 56), (56, 46, 66, 56)))
    layer(image, BRONZE, polygons=([(32, 74), (40, 64), (50, 70), (60, 64), (68, 74), (60, 70), (50, 76), (40, 70)],))
    layer(image, EMBER, polygons=([(70, 6), (76, 18), (88, 12), (82, 24), (94, 30), (80, 30), (76, 20), (68, 18)],))


def livid(image):
    layer(image, BRONZE, boxes=(((10, 12, 52, 90), 4),))
    layer(image, VIOLET, boxes=(((16, 18, 46, 86), 2),))
    layer(image, WOOD, polygons=([(46, 18), (64, 26), (64, 92), (46, 86)],))
    layer(image, GOLD, ellipses=((54, 52, 60, 58),))
    layer(image, RED, polygons=([(66, 46), (80, 46), (80, 36), (96, 52), (80, 68), (80, 58), (66, 58)],))


def psycho(image):
    layer(image, BONE, ellipses=((20, 10, 80, 70),))
    layer(image, BONE, boxes=(((32, 56, 68, 86), 6),))
    layer(image, BLOOD, ellipses=((30, 30, 46, 46), (54, 30, 70, 46)))
    layer(image, FIRE, ellipses=((35, 35, 41, 41), (59, 35, 65, 41)))
    layer(image, BRONZE, polygons=([(40, 62), (60, 62), (56, 80), (44, 80)],))
    layer(image, BLOOD, polygons=([(70, 70), (76, 82), (70, 94), (64, 82)], [(22, 66), (27, 76), (22, 86), (17, 76)]))


# Index = GUI button sprite number - 50 (GBS_creature_states_defend .. GBS_creature_states_scavng).
ARTWORK = (
    ("defend", rooms.guard_post), ("attack", notes.combat), ("getgold", notes.coin), ("retreat", retreat),
    ("sleep", sleep), ("angry", angry), ("research", rooms.library), ("train", rooms.training),
    ("lair", rooms.lair), ("hungry", notes.food), ("temple", rooms.temple), ("livid", livid),
    ("call_to_arms", spells.call_to_arms), ("barracks", rooms.barracks), ("scavenged", rooms.scavenger),
    ("torture", rooms.torture), ("prison", rooms.prison), ("manufacture", rooms.workshop),
    ("psycho", psycho), ("scavenging", rooms.scavenger),
)


def main():
    import sys
    atlas = Image.new("RGBA", (len(ARTWORK) * SIZE, SIZE))
    for index, (_, draw) in enumerate(ARTWORK):
        image = Image.new("RGBA", (DRAW_SIZE, DRAW_SIZE))
        draw(image)
        atlas.paste(image.resize((SIZE, SIZE), Image.Resampling.LANCZOS), (index * SIZE, 0))
    root = Path(__file__).resolve().parent.parent
    atlas.save(root / "config/fxdata/creature-states.png", optimize=True)
    if "--preview" in sys.argv:
        from PIL import ImageDraw
        cols = 10
        sheet = Image.new("RGBA", (cols * 140, 2 * 150), (58, 40, 28, 255))
        text = ImageDraw.Draw(sheet)
        for index, (code, _) in enumerate(ARTWORK):
            x, y = (index % cols) * 140, (index // cols) * 150
            sheet.alpha_composite(atlas.crop((index * SIZE, 0, index * SIZE + SIZE, SIZE)), (x + 6, y + 2))
            text.text((x + 6, y + 132), f"{50 + index} {code}", fill=(240, 220, 170))
        sheet.save(sys.argv[sys.argv.index("--preview") + 1])


if __name__ == "__main__":
    main()
