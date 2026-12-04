#!/usr/bin/env python3
"""Draw the six Keeper Nexus Options icons in the sidebar's bronze style."""

from math import cos, pi, sin
from pathlib import Path

from PIL import Image

from generate_sidebar_icons import DRAW_SIZE, SIZE, Mask, shade


def storage(mark, load):
    mark.polygon([(14, 59), (25, 59), (30, 69), (70, 69), (75, 59),
                  (86, 59), (86, 82), (79, 88), (21, 88), (14, 82)])
    mark.box((27, 76, 73, 80), fill=0)
    if load:
        mark.polygon([(50, 12), (73, 40), (57, 40), (57, 60), (43, 60), (43, 40), (27, 40)])
    else:
        mark.polygon([(43, 12), (57, 12), (57, 32), (73, 32), (50, 60), (27, 32), (43, 32)])


def graphics(mark):
    mark.box((13, 17, 87, 70), 5)
    mark.box((21, 25, 79, 61), 2, fill=0)
    mark.box((44, 70, 56, 82))
    mark.box((32, 81, 68, 87), 2)
    mark.polygon([(50, 30), (61, 43), (50, 56), (39, 43)])


def sound(mark):
    mark.polygon([(14, 39), (29, 39), (47, 23), (51, 23), (51, 77), (47, 77), (29, 61), (14, 61)])
    for start, end in ((20, 28), (33, 41)):
        steps = [r * pi / 24 for r in range(-8, 9)]
        mark.polygon([(52 + end * cos(a), 50 + end * sin(a)) for a in steps] +
                     [(52 + start * cos(a), 50 + start * sin(a)) for a in reversed(steps)])


def assist(mark):
    mark.box((25, 25, 75, 75), 4)
    mark.box((36, 36, 64, 64), 2, fill=0)
    mark.box((44, 44, 56, 56), 1)
    for pin in (33, 48, 63):
        mark.box((pin, 13, pin + 4, 25))
        mark.box((pin, 75, pin + 4, 87))
        mark.box((13, pin, 25, pin + 4))
        mark.box((75, pin, 87, pin + 4))


def quit_game(mark):
    mark.polygon([(16, 86), (16, 27), (27, 16), (53, 16), (63, 26), (63, 38), (54, 38),
                  (54, 30), (48, 24), (31, 24), (25, 30), (25, 77), (54, 77), (54, 66),
                  (63, 66), (63, 86)])
    mark.polygon([(38, 46), (70, 46), (70, 34), (91, 51), (70, 68), (70, 56), (38, 56)])


def main():
    atlas = Image.new("RGBA", (6 * SIZE, SIZE))
    for index, draw in enumerate((lambda mark: storage(mark, True), lambda mark: storage(mark, False),
                                  graphics, sound, assist, quit_game)):
        mask = Mask()
        draw(mask)
        icon = Image.new("RGBA", (DRAW_SIZE, DRAW_SIZE))
        shade(icon, mask.image)
        atlas.paste(icon.resize((SIZE, SIZE), Image.Resampling.LANCZOS), (index * SIZE, 0))
    output = Path(__file__).resolve().parent.parent / "config/fxdata/dialog-options.png"
    atlas.save(output, optimize=True)


if __name__ == "__main__":
    main()
