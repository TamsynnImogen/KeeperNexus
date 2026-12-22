"""Two 5x5 Arenas beside the Sandbox heart, with fighters to train."""
from pathlib import Path
import shutil
import sys
import importlib

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root))
from tools.hatchery.stage import BASE, OUT, cx, cy, prepare, sandbox
from tools.room_pbr_stage import install_pbr

ARENA = 81
ARENA_WALL = 82
KITS = ('hatchery','lair','library','training','prison','torture','workshop','scavenger','temple',
        'graveyard','barracks','bridges','guardpost','alchemy')
game = OUT/'arena'
residents = [('TROLL',-1,4), ('DEMONSPAWN',4,-1), ('BILE_DEMON',-4,1)]
# Claimed yard east of the main arena, holding a second, walled 5x5 arena.
# Arena walls run along its north, west and south sides, with fortified
# corners, so the ladder in the middle of the west rim backs onto a gallery
# wall. The east side is open.
# A claimed corridor at (52,46) links the yard to the heart side.
yard = [(x,y) for x in range(53,62) for y in range(37,48)] + [(52,46)]
small = [(x,y) for x in range(55,60) for y in range(40,45)]
walls = ([(x,39,ARENA_WALL) for x in range(55,60)] + [(54,y,ARENA_WALL) for y in range(40,45)]
         + [(x,45,ARENA_WALL) for x in range(55,60)] + [(54,39,4),(60,39,4),(54,45,4),(60,45,4)])

def install(fx=game/'fxdata'):
    install_pbr(fx,'arena')
    shutil.copyfile(root/'art/arena/mesh/nexus-arena.dat',fx/'nexus-arena.dat')

def setup():
    standard = sandbox.terrain
    def terrain():
        slabs, owners = standard()
        for x,y in yard:
            slabs[y][x], owners[y][x] = sandbox.CLAIMED, sandbox.PLAYER
        for x,y in small:
            slabs[y][x] = ARENA
        for x,y,kind in walls:
            slabs[y][x] = kind
        return slabs, owners
    sandbox.terrain = terrain
    try:
        prepare('arena', ARENA, residents)
    finally:
        sandbox.terrain = standard
    for kit in KITS:
        importlib.import_module(f'tools.{kit}.stage').install(game/'fxdata')
    with (game/'levels/nexus_sandbox/map30000.txt').open('a') as level:
        level.write("""
REVEAL_MAP_RECT(PLAYER0,171,127,30,36)
IF(PLAYER0,GAME_TURN >= 2)
    ROOM_AVAILABLE(PLAYER0,ARENA,1,1)
ENDIF
""")

if __name__=='__main__':
    setup()
    install()
