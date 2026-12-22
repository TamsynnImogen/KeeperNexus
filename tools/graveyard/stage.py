"""Graveyard gallery with native burial and vampire production."""
from pathlib import Path
import shutil
import sys

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root))
from tools.hatchery.stage import BASE, OUT, cx, cy, prepare, install as install_hatchery
from tools.lair.stage import install as install_lair
from tools.library.stage import install as install_library
from tools.training.stage import install as install_training
from tools.prison.stage import install as install_prison
from tools.torture.stage import install as install_torture
from tools.workshop.stage import install as install_workshop
from tools.scavenger.stage import install as install_scavenger
from tools.temple.stage import install as install_temple
from tools.room_pbr_stage import install_pbr

GRAVEYARD = 34
game = OUT/'graveyard'
residents = [('IMP',-5,-2), ('IMP',2,-5), ('IMP',5,2), ('IMP',-2,5)]
bodies = [('ARCHER',-9,y) for y in (-6,-3,0,3,6)] + [('THIEF',x,9) for x in (-6,-3,0,3,6)]

def install(fx=game/'fxdata'):
    install_pbr(fx,'graveyard')
    shutil.copyfile(root/'art/graveyard/mesh/nexus-graveyard.dat',fx/'nexus-graveyard.dat')

def setup():
    prepare('graveyard', GRAVEYARD, residents)
    for kit in (install_hatchery, install_lair, install_library, install_training,
                install_prison, install_torture, install_workshop, install_scavenger, install_temple):
        kit(game/'fxdata')
    folder = game/'levels/nexus_sandbox'
    path = folder/'map30000.tngfx'
    first = 9+len(residents)
    things = path.read_text().replace(f'ThingsCount = {first}',f'ThingsCount = {first+25}')
    # Prebuilt rooms need the markers normally created by slab34 placement.
    for i in range(25):
        x,y = cx+i%5-2,cy+i//5-2
        things += f"""
[thing{first+i}]
ThingType = "Object"
SubtypeStringID = "GRAVE_STONE"
Ownership = 0
ParentTile = {85*y+x}
SubtileX = [{3*x+1},128]
SubtileY = [{3*y+1},128]
SubtileZ = [1,0]
"""
    path.write_text(things)
    with (folder/'map30000.txt').open('a') as level:
        level.write("""
IF(PLAYER0,GAME_TURN >= 2)
    ROOM_AVAILABLE(PLAYER0,GRAVEYARD,1,1)
ENDIF
""")
    # Let imps collect real corpses from the two adjoining corridors.
    with (folder/'map30000.lua').open('w') as level:
        level.write('function OnGameStart()\n')
        for model,dx,dy in bodies:
            level.write(f'    AddCorpseToLevel("{model}", {{stl_x={3*cx+1+dx}, stl_y={3*cy+1+dy}}}, 1)\n')
        level.write('end\n')

if __name__=='__main__':
    setup()
    install()
