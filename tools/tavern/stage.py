"""A 5x5 Tavern beside the Sandbox heart, and a walled 4x3 Tavern in a yard."""
from pathlib import Path
import shutil
import sys
import importlib

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root))
from tools.hatchery.stage import BASE, OUT, cx, cy, prepare, sandbox
from tools.room_pbr_stage import install_pbr

TAVERN = 87
TAVERN_WALL = 88
KITS = ('hatchery','lair','library','training','prison','torture','workshop','scavenger','temple',
        'graveyard','barracks','bridges','guardpost','alchemy','arena','den','spirit')
game = OUT/'tavern'
residents = [('TROLL',-1,4), ('BILE_DEMON',4,-1), ('ORC',-4,1)]
# Claimed yard east of the main Chamber, holding a walled 4x3 Tavern. Its
# walls run along the north, west and south sides, with fortified corners, so
# benches, kegs and corner bread baskets stand against them. The east side is open.
# A claimed corridor at (52,46) links the yard to the heart side.
yard = [(x,y) for x in range(53,62) for y in range(37,48)] + [(52,46)]
small = [(x,y) for x in range(55,59) for y in range(40,43)]
walls = ([(x,39,TAVERN_WALL) for x in range(55,59)] + [(54,y,TAVERN_WALL) for y in range(40,43)]
         + [(x,43,TAVERN_WALL) for x in range(55,59)] + [(54,39,4),(59,39,4),(54,43,4),(59,43,4)])

def install(fx=game/'fxdata'):
    install_pbr(fx,'tavern')
    shutil.copyfile(root/'art/tavern/mesh/nexus-tavern.dat',fx/'nexus-tavern.dat')

def setup():
    standard = sandbox.terrain
    def terrain():
        slabs, owners = standard()
        for x,y in yard:
            slabs[y][x], owners[y][x] = sandbox.CLAIMED, sandbox.PLAYER
        for x,y in small:
            slabs[y][x] = TAVERN
        for x,y,kind in walls:
            slabs[y][x] = kind
        return slabs, owners
    sandbox.terrain = terrain
    try:
        prepare('tavern', TAVERN, residents)
    finally:
        sandbox.terrain = standard
    for kit in KITS:
        importlib.import_module(f'tools.{kit}.stage').install(game/'fxdata')
    with (game/'levels/nexus_sandbox/map30000.txt').open('a') as level:
        level.write("""
REVEAL_MAP_RECT(PLAYER0,171,127,30,36)
IF(PLAYER0,GAME_TURN >= 2)
    ROOM_AVAILABLE(PLAYER0,TAVERN,1,1)
ENDIF
""")

if __name__=='__main__':
    setup()
    install()
