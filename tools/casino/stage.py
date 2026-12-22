"""A 5x5 Casino beside the Sandbox heart, and a walled 4x3 Casino in a yard."""
from pathlib import Path
import shutil
import sys
import importlib

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root))
from tools.hatchery.stage import BASE, OUT, cx, cy, prepare, sandbox
from tools.room_pbr_stage import install_pbr

CASINO = 93
CASINO_WALL = 94
KITS = ('hatchery','lair','library','training','prison','torture','workshop','scavenger','temple',
        'graveyard','barracks','bridges','guardpost','alchemy','arena','den','spirit','tavern')
game = OUT/'casino'
residents = [('DARK_MISTRESS',-1,4), ('ORC',4,-1), ('TROLL',-4,1)]
# Claimed yard east of the main Chamber, holding a walled 4x3 Casino. Its
# walls run along the north, west and south sides, with fortified corners, so
# dice tables, stools and corner coin urns stand against them. The east side is open.
# A claimed corridor at (52,46) links the yard to the heart side.
yard = [(x,y) for x in range(53,62) for y in range(37,48)] + [(52,46)]
small = [(x,y) for x in range(55,59) for y in range(40,43)]
walls = ([(x,39,CASINO_WALL) for x in range(55,59)] + [(54,y,CASINO_WALL) for y in range(40,43)]
         + [(x,43,CASINO_WALL) for x in range(55,59)] + [(54,39,4),(59,39,4),(54,43,4),(59,43,4)])

def install(fx=game/'fxdata'):
    install_pbr(fx,'casino')
    shutil.copyfile(root/'art/casino/mesh/nexus-casino-kit.dat',fx/'nexus-casino-kit.dat')

def setup():
    standard = sandbox.terrain
    def terrain():
        slabs, owners = standard()
        for x,y in yard:
            slabs[y][x], owners[y][x] = sandbox.CLAIMED, sandbox.PLAYER
        for x,y in small:
            slabs[y][x] = CASINO
        for x,y,kind in walls:
            slabs[y][x] = kind
        return slabs, owners
    sandbox.terrain = terrain
    try:
        prepare('casino', CASINO, residents)
    finally:
        sandbox.terrain = standard
    for kit in KITS:
        importlib.import_module(f'tools.{kit}.stage').install(game/'fxdata')
    with (game/'levels/nexus_sandbox/map30000.txt').open('a') as level:
        level.write("""
REVEAL_MAP_RECT(PLAYER0,171,127,30,36)
IF(PLAYER0,GAME_TURN >= 2)
    ROOM_AVAILABLE(PLAYER0,CASINO,1,1)
ENDIF
""")

if __name__=='__main__':
    setup()
    install()
