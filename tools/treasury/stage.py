"""An isolated 5x5 test vault with actual KeeperFX hoards, including all five tiers."""
from pathlib import Path
import shutil
import sys

root = Path(__file__).resolve().parents[2]
sys.path.insert(0,str(root))
from tools.room_pbr_stage import install_pbr
from tools.corridor.stage import OUT, BASE, sandbox, stage, install_heart, install_materials, install_meshes
from tools.portal.stage import install as install_portal

TREASURE = 16
cx,cy = 49,42
hoards = [(-1,0,2), (1,0,5), (0,1,1), (0,0,3), (0,-1,4)]

def gallery(folder):
    standard = sandbox.terrain
    def layout():
        slabs,owners = standard()
        for y in range(cy-3,cy+5):
            for x in range(cx-4,cx+4):
                dx,dy = x-cx,y-cy
                radius = max(abs(dx),abs(dy))
                if radius <= 2:
                    kind = TREASURE
                elif radius == 3 and (dx,dy) not in ((-3,0),(0,3)):
                    kind = 4
                elif (dx < -2 and abs(dy)<=1) or (dy==4 and abs(dx)<=2):
                    kind = sandbox.CLAIMED
                else:
                    continue
                slabs[y][x],owners[y][x] = kind,sandbox.PLAYER
        return slabs,owners
    sandbox.terrain = layout
    try:
        for ext,data in sandbox.terrain_files().items():
            (folder/('map30000.'+ext)).write_bytes(data)
    finally:
        sandbox.terrain = standard
    doors = [(-3,0,1),(0,3,0)]
    things = sandbox.starting_things().replace('ThingsCount = 9',f'ThingsCount = {9+len(hoards)+len(doors)}')
    for i,(dx,dy,axis) in enumerate(doors,9):
        things += f'''
[thing{i}]
ThingType = "Door"
SubtypeStringID = "STEEL"
Ownership = {sandbox.PLAYER}
SubtileX = [{3*(cx+dx)+1}, 128]
SubtileY = [{3*(cy+dy)+1}, 128]
SubtileZ = [1, 0]
DoorOrientation = {axis}
DoorLocked = 0
'''
    for i,(dx,dy,tier) in enumerate(hoards,9+len(doors)):
        things += f'''
[thing{i}]
ThingType = "Object"
SubtypeStringID = "GOLD_HOARD_{tier}"
Ownership = {sandbox.PLAYER}
SubtileX = [{3*(cx+dx)+1}, 128]
SubtileY = [{3*(cy+dy)+1}, 128]
SubtileZ = [1, 0]
'''
    (folder/'map30000.tngfx').write_text(things)
    x,y = 3*cx+1,3*cy+1
    # A soft central pool with smaller pools along the locks.
    sources = [(0,0,29,10),(-2,0,21,6),(2,0,21,6),(0,-2,21,6),(0,2,21,6)]
    lights = sandbox.lighting().replace('LightsCount = 5',f'LightsCount = {5+len(sources)}')
    for i,(dx,dy,intensity,radius) in enumerate(sources,5):
        lights += f"""
[light{i}]
LightIntensity = {intensity}
LightRange = [{radius}, 0]
ParentTile = {(cy+dy)*sandbox.SIZE+cx+dx}
SubtileX = [{x+3*dx},128]
SubtileY = [{y+3*dy},128]
SubtileZ = [3,64]
"""
    (folder/'map30000.lgtfx').write_text(lights)
    (folder/'map30000.aptfx').write_text(f'''[common]
ActionPointsCount = 1
[actionpoint0]
PointNumber = 1
SubtileX = [{x},128]
SubtileY = [{y},128]
PointRange = [1,0]
''')
    original = (BASE/'levels/nexus_sandbox/map30000.txt').read_text()
    (folder/'map30000.txt').write_text(original+f'''
REVEAL_MAP_RECT(PLAYER0,{x},{y},24,24)
IF(PLAYER0,GAME_TURN >= 45)
    ZOOM_TO_LOCATION(PLAYER0,1)
ENDIF
''')

def install(fx=OUT/'treasury/fxdata'):
    if not (fx.parent/'.corridor-test').is_file() or not (fx/'heart-v1.flag').is_file():
        raise RuntimeError('Expected an isolated preview with the PBR atlas')
    install_pbr(fx,'treasury')
    shutil.copyfile(root/'art/treasury/mesh/nexus-treasury.dat',fx/'nexus-treasury.dat')

if __name__=='__main__':
    stage('treasury')
    fx = OUT/'treasury/fxdata'
    install_meshes(fx)
    install_materials(fx)
    install_heart(fx)
    install_portal(fx)
    gallery(OUT/'treasury/levels/nexus_sandbox')
    install()
