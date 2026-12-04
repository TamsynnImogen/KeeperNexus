"""Generate the Keeper Nexus Sandbox from the stock terrain definitions."""

from array import array
from collections import Counter
from pathlib import Path
import struct
import sys
import tomllib


ROOT = Path(__file__).resolve().parents[1]
DESTINATION = ROOT / "levels" / "nexus_sandbox"
MAP = "map30000"
SIZE = 85
SUBTILES_PER_SLAB = 3
SUBTILES = SIZE * SUBTILES_PER_SLAB + 1

ROCK, GOLD, EARTH = 0, 1, 2
PATH, CLAIMED, LAVA, WATER, PORTAL = 10, 11, 12, 13, 14
HEART, GEMS = 26, 52
BLOOD, TOXIC = 75, 76
ABYSS, PERMAFROST, BRIMSTONE = 61, 78, 79
PLAYER, NEUTRAL = 0, 5
HEART_CENTER = (42, 42)
PORTAL_CENTER = (54, 42)


def terrain():
    slabs = [[EARTH] * SIZE for _ in range(SIZE)]
    owners = [[NEUTRAL] * SIZE for _ in range(SIZE)]

    def fill(x0, y0, x1, y1, kind, owner=NEUTRAL):
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                slabs[y][x], owners[y][x] = kind, owner

    for rect in ((0, 0, 84, 1), (0, 83, 84, 84), (0, 2, 1, 82), (83, 2, 84, 82)):
        fill(*rect, ROCK)
    hx, hy = HEART_CENTER
    fill(hx - 2, hy - 2, hx + 2, hy + 2, CLAIMED, PLAYER)
    fill(hx - 1, hy - 1, hx + 1, hy + 1, HEART, PLAYER)

    # The player can dig their own routes to the mines, portal and liquids.
    fill(32, 40, 33, 44, GOLD)
    fill(31, 41, 31, 43, GEMS)
    fill(28, 37, 29, 47, GOLD)
    px, py = PORTAL_CENTER
    fill(px - 1, py - 1, px + 1, py + 1, PORTAL)
    fill(68, 39, 69, 45, GOLD)
    fill(70, 41, 70, 43, GEMS)
    fill(34, 52, 44, 59, WATER)
    fill(51, 53, 61, 59, LAVA)
    fill(29, 25, 38, 31, BLOOD)
    fill(50, 25, 60, 31, TOXIC)
    fill(39, 31, 45, 33, GOLD)
    fill(41, 30, 43, 30, GEMS)
    # WFTO terrain. Permafrost thaws from blasts, fire or new lava. Brimstone
    # only goes up in an explosion, taking the seam and nearby earth with it.
    fill(14, 34, 17, 50, PERMAFROST)
    fill(62, 53, 63, 59, PERMAFROST)
    fill(75, 34, 77, 50, BRIMSTONE)
    fill(72, 47, 74, 49, BRIMSTONE)
    # The abyss cannot be bridged; only flying creatures cross it.
    fill(34, 66, 61, 71, ABYSS)
    return slabs, owners


def terrain_files():
    slabs, owners = terrain()
    config = ROOT / "config" / "fxdata"
    with (config / "columnset.toml").open("rb") as stream:
        columns = tomllib.load(stream)
    with (config / "slabset.toml").open("rb") as stream:
        slabset = tomllib.load(stream)

    def patterns(x, y):
        kind = slabs[y][x]
        if kind == HEART and (x, y) != HEART_CENTER:
            kind = CLAIMED
        if kind == PORTAL and (x, y) != PORTAL_CENTER:
            kind = PATH
        return slabset[f"slab{kind}"]["CENTER"]["Columns"]

    terrain_columns = [[patterns(x, y) for x in range(SIZE)] for y in range(SIZE)]
    column_ids = {0: 0}
    for row in terrain_columns:
        for pattern in row:
            for column in pattern:
                column_ids.setdefault(column, len(column_ids))
    rock = terrain_columns[0][0][0]
    column_map = array("h")
    ownership = bytearray()
    for y in range(SUBTILES):
        for x in range(SUBTILES):
            sx, dx = divmod(x, SUBTILES_PER_SLAB)
            sy, dy = divmod(y, SUBTILES_PER_SLAB)
            inside = sx < SIZE and sy < SIZE
            source = terrain_columns[sy][sx][dy * SUBTILES_PER_SLAB + dx] if inside else rock
            column_map.append(-column_ids[source])
            ownership.append(owners[sy][sx] if inside else NEUTRAL)
    column_file = bytearray(struct.pack("<II", len(column_ids), 0))
    column_uses = Counter(-index for index in column_map)
    for source, index in column_ids.items():
        col = columns[f"column{source}"]
        # Keep these columns available when the engine adds its slabset columns.
        bitfields = (col["Lintel"] << 1) | (1 if index else 0)
        column_file.extend(struct.pack("<HBHHB8H", column_uses[index], bitfields, col["SolidMask"],
            col["FloorTexture"], col["Orientation"], *col["Cubes"]))

    if sys.byteorder != "little":
        column_map.byteswap()
    return {
        "slb": struct.pack(f"<{SIZE * SIZE}H", *(tile for row in slabs for tile in row)),
        "clm": column_file,
        "dat": column_map.tobytes(),
        "own": ownership,
        "wib": bytes(SUBTILES * SUBTILES),
        "inf": b"\0",
    }


def starting_things():
    hx, hy = HEART_CENTER
    things = [("Object", "SOUL_CONTAINER", PLAYER, hx, hy, 3)]
    ring_positions = ((-2, -2), (0, -2), (2, -2), (-2, 0), (2, 0), (-2, 2), (0, 2), (2, 2))
    things += [("Creature", "IMP", PLAYER, hx + dx, hy + dy, 1) for dx, dy in ring_positions]
    result = [f"[common]\nThingsCount = {len(things)}\n"]
    for i, (kind, model, owner, x, y, z) in enumerate(things):
        result.append(f'\n[thing{i}]\nThingType = "{kind}"\nSubtypeStringID = "{model}"\nOwnership = {owner}\n'
                      f'SubtileX = [{x * 3 + 1}, 128]\nSubtileY = [{y * 3 + 1}, 128]\nSubtileZ = [{z}, 0]\n')
        if kind == "Creature":
            result.append("CreatureLevel = 1\n")
    return "".join(result)


def lighting():
    hx, hy = HEART_CENTER
    lamps = ((hx - 1, hy - 1), (hx + 1, hy - 1), (hx - 1, hy + 1), (hx + 1, hy + 1), PORTAL_CENTER)
    result = [f"[common]\nLightsCount = {len(lamps)}\n"]
    for i, (x, y) in enumerate(lamps):
        result.append(f"\n[light{i}]\nLightIntensity = 32\nLightRange = [12, 0]\nParentTile = {y * SIZE + x}\n"
                      f"SubtileX = [{x * 3 + 1}, 128]\nSubtileY = [{y * 3 + 1}, 128]\nSubtileZ = [3, 64]\n")
    return "".join(result)


def make_map():
    files = terrain_files()
    files["aptfx"] = b"[common]\nActionPointsCount = 0\n"
    files["lgtfx"] = lighting().encode("ascii")
    files["tngfx"] = starting_things().encode("ascii")
    for extension, data in files.items():
        (DESTINATION / f"{MAP}.{extension}").write_bytes(data)


if __name__ == "__main__":
    make_map()
