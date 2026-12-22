"""Stage the portal demonstration in its own copy of the sandbox."""
from pathlib import Path
import sys
import shutil

root=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(root))
from tools.room_pbr_stage import install_pbr
from tools.corridor.stage import OUT, BASE, sandbox, stage, install_heart, install_meshes, install_materials

def install(fx):
    if (fx.parent/'.corridor-test').is_file() and (fx/'heart-v1.flag').is_file():
        install_pbr(fx,'portal')
        shutil.copyfile(root/'art/portal/mesh/nexus-portal.dat',fx/'nexus-portal.dat')
    else:
        raise RuntimeError('Expected an isolated Heart preview')

def gallery(folder):
    px,py=sandbox.PORTAL_CENTER
    standard=sandbox.terrain
    def layout():
        slabs,owners=standard()
        for y in range(py-3,py+4):
            for x in range(px-3,px+4):
                dx,dy=x-px,y-py
                if max(abs(dx),abs(dy))<=1:continue
                if (dx==2 and -2<=dy<=1) or (dy==-2 and -1<=dx<=2):
                    slabs[y][x]=4
                elif dx<=2 and dy>=-2:
                    slabs[y][x]=sandbox.CLAIMED
                else:continue
                owners[y][x]=sandbox.PLAYER
        return slabs,owners
    sandbox.terrain=layout
    try:
        for ext,data in sandbox.terrain_files().items():
            (folder/('map30000.'+ext)).write_bytes(data)
    finally:
        sandbox.terrain=standard
    (folder/'map30000.tngfx').write_text(sandbox.starting_things())
    (folder/'map30000.lgtfx').write_text(sandbox.lighting())
    x,y=3*px+1,3*py+1
    (folder/'map30000.aptfx').write_text(f'''[common]
ActionPointsCount = 1
[actionpoint0]
PointNumber = 1
SubtileX = [{x},128]
SubtileY = [{y},128]
PointRange = [1,0]
''')
    original=(BASE/'levels/nexus_sandbox/map30000.txt').read_text()
    (folder/'map30000.txt').write_text(original+f'''
REM Preview only. Reveal the gate and let one complete cycle play before capture.
REVEAL_MAP_RECT(PLAYER0,{x},{y},25,25)
IF(PLAYER0,GAME_TURN >= 45)
    ZOOM_TO_LOCATION(PLAYER0,1)
ENDIF
IF(PLAYER0,GAME_TURN >= 260)
    CHANGE_SLAB_OWNER({px},{py},PLAYER0)
ENDIF
''')

if __name__=='__main__':
    stage('portal')
    fx=OUT/'portal/fxdata'
    install_meshes(fx)
    install_materials(fx)
    install_heart(fx)
    install(fx)
    gallery(OUT/'portal/levels/nexus_sandbox')
