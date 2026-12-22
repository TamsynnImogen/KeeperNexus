"""Oak bridges over the water and basalt causeways over the lava in the Sandbox."""
from pathlib import Path
import shutil
import sys

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root))
from tools.corridor.stage import OUT, BASE, sandbox, stage, install_heart, install_materials, install_meshes
from tools.room_pbr_stage import install_pbr
import importlib

BRIDGE = 51
KITS = ('portal','treasury','hatchery','lair','library','training','prison','torture',
        'workshop','scavenger','temple','graveyard','barracks')
game = OUT/'bridges'

def layout():
    """Bridge and approach slabs. Every edge shape appears in both materials."""
    claimed = [(42,y) for y in range(45,51)] + [(x,50) for x in range(39,57)]
    claimed += [(39,51),(56,51),(56,52)]
    oak = [(39,y) for y in range(52,60)] + [(x,55) for x in range(35,44)]
    oak += [(40,57),(41,57),(42,57),(41,58),(42,58),(36,58)]
    basalt = [(56,y) for y in range(53,60)] + [(55,56)]
    basalt += [(x,y) for x in range(52,55) for y in range(55,58)] + [(60,58)]
    return claimed, oak, basalt

def install(fx=game/'fxdata'):
    install_pbr(fx,'bridges')
    shutil.copyfile(root/'art/bridges/mesh/nexus-bridges.dat',fx/'nexus-bridges.dat')

def setup():
    stage('bridges')
    fx = game/'fxdata'
    install_meshes(fx)
    install_materials(fx)
    install_heart(fx)
    for kit in KITS:
        importlib.import_module(f'tools.{kit}.stage').install(fx)
    claimed, oak, basalt = layout()
    standard = sandbox.terrain
    def terrain():
        slabs, owners = standard()
        for x,y in claimed:
            slabs[y][x], owners[y][x] = sandbox.CLAIMED, sandbox.PLAYER
        for x,y in oak + basalt:
            slabs[y][x], owners[y][x] = BRIDGE, sandbox.PLAYER
        return slabs, owners
    sandbox.terrain = terrain
    folder = game/'levels/nexus_sandbox'
    try:
        for ext, data in sandbox.terrain_files().items():
            (folder/('map30000.'+ext)).write_bytes(data)
    finally:
        sandbox.terrain = standard
    # Name the liquid under every bridge so slabs surrounded by bridge are not guessed.
    wlb = bytearray(sandbox.SIZE*sandbox.SIZE)
    for liquid, slabs in ((2, oak), (1, basalt)):
        for x,y in slabs:
            wlb[y*sandbox.SIZE+x] = liquid
    (folder/'map30000.wlb').write_bytes(bytes(wlb))
    original = (BASE/'levels/nexus_sandbox/map30000.txt').read_text()
    (folder/'map30000.txt').write_text(original+"""
REVEAL_MAP_RECT(PLAYER0,141,166,72,36)
IF(PLAYER0,GAME_TURN >= 2)
    ROOM_AVAILABLE(PLAYER0,BRIDGE,1,1)
ENDIF
""")

if __name__ == '__main__':
    setup()
    install()
