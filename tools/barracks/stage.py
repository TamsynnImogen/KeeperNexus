"""Barracks muster hall with maidens and a demonspawn reporting for duty."""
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
from tools.graveyard.stage import install as install_graveyard
from tools.room_pbr_stage import install_pbr

BARRACKS = 40
game = OUT/'barracks'
# Maidens take barracks duty as their primary job. They arrive from the corridors.
residents = [('MAIDEN',-9,-3), ('MAIDEN',-9,3), ('MAIDEN',-3,9), ('DEMONSPAWN',3,9)]

def install(fx=game/'fxdata'):
    install_pbr(fx,'barracks')
    shutil.copyfile(root/'art/barracks/mesh/nexus-barracks.dat',fx/'nexus-barracks.dat')

def setup():
    prepare('barracks', BARRACKS, residents)
    for kit in (install_hatchery, install_lair, install_library, install_training, install_prison,
                install_torture, install_workshop, install_scavenger, install_temple, install_graveyard):
        kit(game/'fxdata')
    folder = game/'levels/nexus_sandbox'
    with (folder/'map30000.txt').open('a') as level:
        level.write("""
IF(PLAYER0,GAME_TURN >= 2)
    ROOM_AVAILABLE(PLAYER0,BARRACKS,1,1)
ENDIF
""")

if __name__=='__main__':
    setup()
    install()
