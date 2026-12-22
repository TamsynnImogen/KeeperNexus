"""Torture Chamber with native station markers and no shared device models."""
from pathlib import Path
import shutil
import sys

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root))
from tools.hatchery.stage import BASE, OUT, cx, cy, prepare, install as install_hatchery
from tools.lair.stage import install as install_lair
from tools.library.stage import install as install_library
from tools.training.stage import install as install_training
from tools.prison.stage import HEROES, install as install_prison
from tools.room_pbr_stage import install_pbr

TORTURE = 22
# Stagger the walk to the lifts so the player can watch after the opening camera move.
residents = [('BARBARIAN',4,5), ('ARCHER',-5,5), ('THIEF',-2,6), ('MONK',5,3)]
game = OUT/'torture'

def install(fx=game/'fxdata'):
    install_pbr(fx,'torture')
    shutil.copyfile(root/'art/torture/mesh/nexus-torture.dat',fx/'nexus-torture.dat')

def setup():
    prepare('torture', TORTURE, residents)
    fx = game/'fxdata'
    for kit in (install_hatchery, install_lair, install_library, install_training, install_prison):
        kit(fx)
    folder = game/'levels/nexus_sandbox'
    path = folder/'map30000.tngfx'
    base, inmates = path.read_text().split('[thing9]',1)
    first = 9+len(residents)
    things = base.replace(f'ThingsCount = {first}',f'ThingsCount = {first+25}')
    things += '[thing9]'+inmates.replace('Ownership = 0',f'Ownership = {HEROES}')
    # Match slab22 in slabset.toml. Prebuilt floors skip object placement.
    for i in range(25):
        dx,dy = i%5-2,i//5-2
        x,y = cx+dx,cy+dy
        kind = 'TORTURER' if max(abs(dx),abs(dy))<2 else 'TORTURE_SPIKE'
        things += f"""
[thing{first+i}]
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
    ROOM_AVAILABLE(PLAYER0,TORTURE,1,1)
ENDIF
""")

if __name__ == '__main__':
    setup()
    install()
