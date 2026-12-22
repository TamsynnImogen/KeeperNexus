"""Temple preview with native statue markers and praying monks."""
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
from tools.room_pbr_stage import install_pbr

from tools.scavenger.stage import install as install_scavenger

TEMPLE = 32
residents = [('MONK',-5,-2), ('MONK',2,-5), ('MONK',5,2), ('MONK',-2,5)]
game = OUT/'temple'

def install(fx=game/'fxdata'):
    install_pbr(fx,'temple')
    shutil.copyfile(root/'art/temple/mesh/nexus-temple.dat',fx/'nexus-temple.dat')

def setup():
    prepare('temple', TEMPLE, residents)
    for kit in (install_hatchery, install_lair, install_library, install_training,
                install_prison, install_torture, install_workshop, install_scavenger):
        kit(game/'fxdata')
    # Match slab32 corner markers on the pre-built gallery map.
    folder = game/'levels/nexus_sandbox'
    path = folder/'map30000.tngfx'
    first = 9+len(residents)
    things = path.read_text().replace(f'ThingsCount = {first}',f'ThingsCount = {first+4}')
    for i,(dx,dy) in enumerate(((-2,-2),(2,-2),(2,2),(-2,2)),first):
        x,y = cx+dx,cy+dy
        things += f"""
[thing{i}]
ThingType = "Object"
SubtypeStringID = "TEMPLE_STATUE"
Ownership = 0
ParentTile = {85*y+x}
SubtileX = [{3*x+1},128]
SubtileY = [{3*y+1},128]
SubtileZ = [2,0]
"""
    path.write_text(things)
    with (folder/'map30000.txt').open('a') as level:
        level.write("""
IF(PLAYER0,GAME_TURN >= 2)
    ROOM_AVAILABLE(PLAYER0,TEMPLE,1,1)
ENDIF
""")
    stats = game/'creatrs/monk.cfg'
    stats.write_text(stats.read_text().replace('PrimaryJobs = RESEARCH','PrimaryJobs = TEMPLE_PRAY'))

if __name__ == '__main__':
    setup()
    install()
