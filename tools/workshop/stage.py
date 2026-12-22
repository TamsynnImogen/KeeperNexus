"""Isolated Workshop with working equipment and fast demonstration recipes."""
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
from tools.room_pbr_stage import install_pbr

WORKSHOP = 28
residents = [('TROLL',-4,-2), ('TROLL',2,-4), ('TROLL',4,2), ('TROLL',-2,4)]
game = OUT/'workshop'
# Prebuilt slabs bypass placement. Match slab28's corner and centre objects.
equipment = [('ANVIL',cx+dx,cy+dy) for dy in (-2,2) for dx in (-2,2)]
equipment += [('WORKSHOP_MACHINE',cx+dx,cy+dy) for dy in (-1,0,1) for dx in (-1,0,1)]

def install(fx=game/'fxdata'):
    install_pbr(fx,'workshop')
    shutil.copyfile(root/'art/workshop/mesh/nexus-workshop.dat',fx/'nexus-workshop.dat')

def setup():
    prepare('workshop', WORKSHOP, residents)
    fx = game/'fxdata'
    for kit in (install_hatchery, install_lair, install_library, install_training, install_prison, install_torture):
        kit(fx)
    folder = game/'levels/nexus_sandbox'
    path = folder/'map30000.tngfx'
    first = 9+len(residents)
    things = path.read_text().replace(f'ThingsCount = {first}',f'ThingsCount = {first+len(equipment)}')
    for i,(kind,x,y) in enumerate(equipment,first):
        things += f"""
[thing{i}]
ThingType = "Object"
SubtypeStringID = "{kind}"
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
    ROOM_AVAILABLE(PLAYER0,WORKSHOP,1,1)
    SET_DOOR_CONFIGURATION(WOOD,MANUFACTUREREQUIRED,420)
    SET_TRAP_CONFIGURATION(ALARM,MANUFACTUREREQUIRED,420)
    DOOR_AVAILABLE(PLAYER0,WOOD,1,0)
    TRAP_AVAILABLE(PLAYER0,ALARM,1,0)
ENDIF
""")

if __name__ == '__main__':
    setup()
    install()
