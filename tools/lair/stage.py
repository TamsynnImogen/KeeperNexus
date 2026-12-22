"""Use native lair assignment and the installed species-specific models."""
from pathlib import Path
import shutil
import sys

root = Path(__file__).resolve().parents[2]
sys.path.insert(0,str(root))
from tools.hatchery.stage import BASE, OUT, cx, cy, prepare, install as install_hatchery
from tools.room_pbr_stage import install_pbr

LAIR = 38
residents = [('DEMONSPAWN',-3,-3),('BILE_DEMON',3,-2),('DARK_MISTRESS',-2,3),('DRAGON',3,3)]

def install(fx=OUT/'lair/fxdata'):
    install_pbr(fx,'lair')
    shutil.copyfile(root/'art/lair/mesh/nexus-lair.dat',fx/'nexus-lair.dat')

def setup():
    prepare('lair', LAIR, residents)
    install_hatchery(OUT/'lair/fxdata')

if __name__=='__main__':
    setup()
    install()
