"""Stand-alone Hatchery with real growing and edible food objects."""
from pathlib import Path
import shutil
import sys

root = Path(__file__).resolve().parents[2]
sys.path.insert(0,str(root))
from tools.room_pbr_stage import install_pbr
from tools.corridor.stage import OUT, BASE, sandbox, stage, install_heart, install_materials, install_meshes
from tools.portal.stage import install as install_portal

from tools.treasury.stage import install as install_treasury

GARDEN = 36
cx,cy = 49,42
flock = [(-4,-4),(-1,-4),(3,-3),(-5,-1),(-2,0),(1,-1),(4,0),(-3,2),(0,3),(3,3),(5,4),(-5,5)]

def gallery(folder, room_kind=GARDEN, residents=None):
    standard = sandbox.terrain
    def layout():
        slabs,owners = standard()
        for y in range(cy-3,cy+5):
            for x in range(cx-4,cx+4):
                dx,dy = x-cx,y-cy
                radius = max(abs(dx),abs(dy))
                if radius <= 2:
                    kind = room_kind
                elif radius == 3 and (dy == -3 or dx == 3):
                    kind = 4
                elif radius == 3 or (dx == -4 and abs(dy)<=1) or (dy == 4 and abs(dx)<=2):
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

    if residents is None:
        residents = [('CHICKEN_GRW' if i%4==3 else 'CHICKEN_MAT',dx,dy) for i,(dx,dy) in enumerate(flock)]
    category = 'Object' if room_kind == GARDEN else 'Creature'
    things = sandbox.starting_things().replace('ThingsCount = 9',f'ThingsCount = {9+len(residents)}')
    for i,(kind,dx,dy) in enumerate(residents):
        things += f'''
[thing{9+i}]
ThingType = "{category}"
SubtypeStringID = "{kind}"
Ownership = {sandbox.PLAYER}
SubtileX = [{3*cx+1+dx}, 128]
SubtileY = [{3*cy+1+dy}, 128]
SubtileZ = [1, 0]
'''
        if category == 'Creature':
            things += 'CreatureLevel = 1\n'
    (folder/'map30000.tngfx').write_text(things)
    x,y = 3*cx+1,3*cy+1
    # A soft central pool with smaller pools around the perimeter.
    sources = [(0,0,26,10),(-2,0,18,6),(2,0,24,6),(0,-2,24,6),(0,2,16,6)]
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


def install(fx=OUT/'hatchery/fxdata'):
    install_pbr(fx,'hatchery')
    shutil.copyfile(root/'art/hatchery/mesh/nexus-hatchery.dat',fx/'nexus-hatchery.dat')

def prepare(mode='hatchery', room_kind=GARDEN, residents=None):
    stage(mode)
    fx=OUT/mode/'fxdata'
    install_meshes(fx)
    install_materials(fx)
    install_heart(fx)
    install_portal(fx)
    install_treasury(fx)
    translation = fx/'translation.toml'
    translation.write_text(translation.read_text().replace('edible micropiglets','edible chickens'))
    gallery(OUT/mode/'levels/nexus_sandbox', room_kind, residents)

if __name__=='__main__':
    prepare()
    install()
