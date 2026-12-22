"""Prison gallery populated through KeeperFX's normal captivity job."""
from pathlib import Path
import shutil
import sys

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root))
from tools.hatchery.stage import BASE, OUT, cx, cy, prepare, install as install_hatchery
from tools.lair.stage import install as install_lair
from tools.library.stage import install as install_library
from tools.training.stage import install as install_training
from tools.room_pbr_stage import install_pbr

PRISON = 20
HEROES = 4
residents = [('BARBARIAN',-2,-2), ('ARCHER',2,-2), ('THIEF',-2,2), ('MONK',2,2)]
game = OUT/'prison'

def install(fx=game/'fxdata'):
    install_pbr(fx,'prison')
    shutil.copyfile(root/'art/prison/mesh/nexus-prison.dat',fx/'nexus-prison.dat')

def setup():
    prepare('prison', PRISON, residents)
    fx = game/'fxdata'
    install_hatchery(fx)
    install_lair(fx)
    install_library(fx)
    install_training(fx)
    folder = game/'levels/nexus_sandbox'
    path = folder/'map30000.tngfx'
    base, inmates = path.read_text().split('[thing9]',1)
    path.write_text(base+'[thing9]'+inmates.replace('Ownership = 0',f'Ownership = {HEROES}'))
    with (folder/'map30000.txt').open('a') as level:
        level.write("""
IF(PLAYER0,GAME_TURN >= 2)
    ROOM_AVAILABLE(PLAYER0,PRISON,1,1)
ENDIF
""")

if __name__ == '__main__':
    setup()
    install()
