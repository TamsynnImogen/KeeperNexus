"""Assemble a Library sandbox using the native research system."""
from pathlib import Path
import shutil
import sys

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root))
from tools.hatchery.stage import BASE, OUT, cx, cy, prepare, install as install_hatchery
from tools.lair.stage import install as install_lair
from tools.room_pbr_stage import install_pbr

LIBRARY = 18
residents = [('SORCEROR', -5, 0), ('SORCEROR', 0, -4), ('SORCEROR', 4, 0)]
game = OUT/'library'

def install(fx=game/'fxdata'):
    install_pbr(fx,'library')
    shutil.copyfile(root/'art/library/mesh/nexus-library.dat',fx/'nexus-library.dat')

if __name__ == '__main__':
    prepare('library', LIBRARY, residents)
    fx = game/'fxdata'
    install_hatchery(fx)
    install_lair(fx)
    install()
