"""Alchemy labs of several sizes beside the Sandbox heart, with brewers on hand."""
from pathlib import Path
import shutil
import sys
import importlib

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root))
from tools.hatchery.stage import BASE, OUT, cx, cy, prepare, sandbox
from tools.room_pbr_stage import install_pbr

ALCHEMY = 68
ALCHEMY_WALL = 69
KITS = ('hatchery','lair','library','training','prison','torture','workshop','scavenger','temple',
        'graveyard','barracks','bridges','guardpost')
game = OUT/'alchemy'
residents = [('WITCH',-1,4), ('SORCEROR',4,-1), ('WIZARD',-4,1)]
# Claimed yard east of the gallery wall, with a lone lab slab, a 3x1 row and a 3x3 lab.
yard = [(x,y) for x in range(53,61) for y in range(37,48)]
small = [(55,39)] + [(x,40) for x in (57,58,59)] + [(x,y) for x in (55,56,57) for y in (44,45,46)]
# Lab walls along the north and fortified walls along the west of the 3x3 lab:
# an inside corner faces the camera, with both kinds of owner wall.
# Only slabs that border the lab become lab walls, as in game.
walls = [(x,43,ALCHEMY_WALL if 55 <= x <= 57 else 4) for x in range(54,59)] + [(54,y,4) for y in range(44,48)]

def install(fx=game/'fxdata'):
    install_pbr(fx,'alchemy')
    shutil.copyfile(root/'art/alchemy/mesh/nexus-alchemy.dat',fx/'nexus-alchemy.dat')

def setup():
    standard = sandbox.terrain
    def terrain():
        slabs, owners = standard()
        for x,y in yard:
            slabs[y][x], owners[y][x] = sandbox.CLAIMED, sandbox.PLAYER
        for x,y in small:
            slabs[y][x] = ALCHEMY
        for x,y,kind in walls:
            slabs[y][x] = kind
        return slabs, owners
    sandbox.terrain = terrain
    try:
        prepare('alchemy', ALCHEMY, residents)
    finally:
        sandbox.terrain = standard
    # Wall torches like the ones fortified walls carry, in front of the yard walls.
    tng = game/'levels/nexus_sandbox/map30000.tngfx'
    text = tng.read_text()
    count = int(text.split('ThingsCount = ')[1].split()[0])
    for i,(x,ox,y,oy) in enumerate(((166,128,132,64),(165,64,136,128))):
        text += f'''
[thing{count+i}]
ThingType = "Object"
SubtypeStringID = "TORCH"
Ownership = {sandbox.PLAYER}
SubtileX = [{x}, {ox}]
SubtileY = [{y}, {oy}]
SubtileZ = [2, 224]
'''
    tng.write_text(text.replace(f'ThingsCount = {count}',f'ThingsCount = {count+2}',1))
    for kit in KITS:
        importlib.import_module(f'tools.{kit}.stage').install(game/'fxdata')
    with (game/'levels/nexus_sandbox/map30000.txt').open('a') as level:
        level.write("""
REVEAL_MAP_RECT(PLAYER0,171,127,30,36)
IF(PLAYER0,GAME_TURN >= 2)
    ROOM_AVAILABLE(PLAYER0,ALCHEMY_LAB,1,1)
ENDIF
""")

if __name__=='__main__':
    setup()
    install()
