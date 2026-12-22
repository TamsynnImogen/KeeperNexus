"""Training ground with native practice posts and live trainees."""
from pathlib import Path
import shutil
import sys

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root))
from tools.hatchery.stage import BASE, OUT, cx, cy, prepare, install as install_hatchery
from tools.lair.stage import install as install_lair
from tools.library.stage import install as install_library
from tools.room_pbr_stage import install_pbr

TRAINING = 24
residents = [('SKELETON',-4,-2), ('ORC',2,-4), ('DEMONSPAWN',4,2), ('ORC',-2,4)]
game = OUT/'training'
posts = [(cx+dx,cy+dy) for dy in (-1,0,1) for dx in (-1,0,1)]

def install(fx=game/'fxdata'):
    install_pbr(fx,'training')
    shutil.copyfile(root/'art/training/mesh/nexus-training.dat',fx/'nexus-training.dat')

def setup():
    prepare('training', TRAINING, residents)
    fx = game/'fxdata'
    install_hatchery(fx)
    install_lair(fx)
    install_library(fx)
    # A prebuilt map bypasses the slab-placement routine which creates the
    # training posts. Give the nine interior slabs their actual game objects.
    folder = game/'levels/nexus_sandbox'
    path = folder/'map30000.tngfx'
    first = 9+len(residents)
    things = path.read_text().replace(f'ThingsCount = {first}', f'ThingsCount = {first+len(posts)}')
    for i,(x,y) in enumerate(posts,first):
        things += f"""
[thing{i}]
ThingType = "Object"
SubtypeStringID = "TRAINING_POST"
Ownership = 0
ParentTile = {85*y+x}
SubtileX = [{3*x+1}, 96]
SubtileY = [{3*y+1}, 128]
SubtileZ = [1, 0]
"""
    path.write_text(things)
    with (folder/'map30000.txt').open('a') as level:
        level.write("""
IF(PLAYER0,GAME_TURN >= 2)
    ROOM_AVAILABLE(PLAYER0,TRAINING,1,1)
ENDIF
""")

if __name__ == '__main__':
    setup()
    install()
