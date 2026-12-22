"""Validate the Temple geometry, native pool columns and monk gallery."""
import filecmp
import struct
import tomllib

import numpy as np
from stage import BASE, game, TEMPLE, root, cx, cy, residents
from tools.room_mesh_check import check_parts
from tools.room_pbr_stage import check_pbr

fx = game/'fxdata'
assert (game/'.corridor-test').is_file()
for room in ('portal','treasury','hatchery','lair','library','training','prison','torture','workshop','scavenger','temple'):
    check_pbr(fx,room)
for name in ('extra-rooms.dat','work-rooms.dat','wfto-props.dat','models/monk.knm'):
    assert filecmp.cmp(fx/name,BASE/'fxdata'/name,shallow=False)
assert not (BASE/'fxdata/nexus-temple.dat').exists()
data = (fx/'nexus-temple.dat').read_bytes()
assert data == (root/'art/temple/mesh/nexus-temple.dat').read_bytes()
assert data[:8] == b'KNTEMP01' and len(data) <= 384*1024
materials = [
    {0,1,2,3,4,5,8,9,10,12,13}, {0,1,4,8,9,10}, {0,1,2,3,4,9}, {2,3,4,9,10},
    {2,3,4,9,10,12}, {0,3,6,7,8,9,10,11,14}, {4,8,9,14,15}, {0,1,2,3,4,5,8,9,10},
]
check_parts(data,materials)
offset = 8
for part in range(len(materials)):
    vertices,faces,_ = struct.unpack_from('<HHH',data,offset)
    offset += 6
    xyz = np.frombuffer(data,dtype='<i2',count=5*vertices,offset=offset).reshape(-1,5)[:,:3]
    if part in (0,1,7):
        assert 366-xyz[:,1].max() >= 128 and np.abs(xyz[:,0]).max() <= 384
    elif part==5:
        assert np.abs(xyz[:,0]).max() <= 384
        assert 194-.55*np.abs(xyz[:,1]).max() >= 128
    else:
        assert np.abs(xyz[:,:2]).max() <= 128
    offset += 10*vertices+7*faces

folder = game/'levels/nexus_sandbox'
slabs = np.fromfile(folder/'map30000.slb','<u2').reshape(85,85)
assert np.all(slabs[cy-2:cy+3,cx-2:cx+3] == TEMPLE)
# Decode the actual map columns. An all-CENTER map has no dry prayer cells.
columns = (folder/'map30000.clm').read_bytes()
terrain = -np.fromfile(folder/'map30000.dat','<i2').reshape(256,256)
with (root/'config/fxdata/columnset.toml').open('rb') as f:
    definitions = tomllib.load(f)
with (root/'config/fxdata/slabset.toml').open('rb') as f:
    wet = tomllib.load(f)['slab32']['CENTER']['Columns']
water = {tuple(definitions[f'column{i}']['Cubes']) for i in wet}
for dy in range(-7,8):
    for dx in range(-7,8):
        index = int(terrain[cy*3+1+dy,cx*3+1+dx])
        cubes = struct.unpack_from('<8H',columns,8+24*index+8)
        assert (cubes in water) == (abs(dx)<=4 and abs(dy)<=4)
        assert (cubes[-1]!=0) == (abs(dx)==abs(dy)==5)
with (folder/'map30000.tngfx').open('rb') as f:
    things = tomllib.load(f)
assert len(residents)==4 and things['common']['ThingsCount']==17
for i,(kind,dx,dy) in enumerate(residents,9):
    monk = things[f'thing{i}']
    assert monk['ThingType']=='Creature' and monk['SubtypeStringID']==kind=='MONK'
    assert monk['Ownership']==0 and max(abs(dx),abs(dy))==5
    assert monk['SubtileX'][0]==3*cx+1+dx and monk['SubtileY'][0]==3*cy+1+dy
corners = {(cx+x,cy+y) for x in (-2,2) for y in (-2,2)}
for i in range(13,17):
    obj = things[f'thing{i}']
    x,y = obj['SubtileX'][0]//3,obj['SubtileY'][0]//3
    assert obj['Ownership']==0 and obj['ParentTile']==85*y+x
    assert obj['ThingType']=='Object' and obj['SubtypeStringID']=='TEMPLE_STATUE'
    corners.remove((x,y))
assert 'PrimaryJobs = TEMPLE_PRAY' in (game/'creatrs/monk.cfg').read_text()
assert 'PrimaryJobs = RESEARCH' in (BASE/'creatrs/monk.cfg').read_text()
print('Temple verified. Eight meshes, four PBR sets, 81 sacrifice cells, 144 perimeter cells and four monks.')
