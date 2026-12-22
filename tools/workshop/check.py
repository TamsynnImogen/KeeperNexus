"""Validate Workshop surface sets, collision footprints and native equipment."""
import filecmp
import struct
import tomllib
import numpy as np
from stage import BASE, game, WORKSHOP, root, cx, cy, residents, equipment
from tools.room_mesh_check import check_parts
from tools.room_pbr_stage import check_pbr

fx = game/'fxdata'
assert (game/'.corridor-test').is_file()
for room in ('portal','treasury','hatchery','lair','library','training','prison','torture','workshop'):
    check_pbr(fx,room)
for name in ('extra-rooms.dat','work-rooms.dat','foundry-decor.dat','wfto-props.dat'):
    assert filecmp.cmp(fx/name,BASE/'fxdata'/name,shallow=False)
assert not (BASE/'fxdata/nexus-workshop.dat').exists()
data = (fx/'nexus-workshop.dat').read_bytes()
assert data == (root/'art/workshop/mesh/nexus-workshop.dat').read_bytes()
assert data[:8] == b'KNWORK01' and len(data) <= 384*1024
materials = [
    {0,1,3,4,8,9,10,11,12,14}, {0,1,3,4,6,7,8,9,10,11,12}, {0,1,11,12}, {0,1,8,10,11},
    {3,6,7,8,9,10,11}, {0,1,3,7,8,9,10,11,12,13,14}, {6,7,8,9,10,11,15}, {6,7,8,9,10,11},
]
check_parts(data,materials)
offset = 8
for part in range(len(materials)):
    vertices,faces,_ = struct.unpack_from('<HHH',data,offset)
    offset += 6
    xyz = np.frombuffer(data,dtype='<i2',count=5*vertices,offset=offset).reshape(-1,5)[:,:3]
    if part < 3:
        # The nearest point of a wall bay must stay in the outer row.
        assert 366-xyz[:,1].max() >= 128 and np.abs(xyz[:,0]).max() <= 384
    else:
        assert np.abs(xyz[:,:2]).max() <= 128
    offset += 10*vertices+7*faces

folder = game/'levels/nexus_sandbox'
slabs = np.fromfile(folder/'map30000.slb','<u2').reshape(85,85)
assert np.all(slabs[cy-2:cy+3,cx-2:cx+3] == WORKSHOP)
with (folder/'map30000.tngfx').open('rb') as f:
    things = tomllib.load(f)
first = 9+len(residents)
assert things['common']['ThingsCount'] == first+13
assert len(set((x,y) for kind,x,y in equipment)) == 13
for i,(kind,x,y) in enumerate(equipment,first):
    station = things[f'thing{i}']
    assert station['ParentTile']==85*y+x and station['Ownership']==0
    assert station['SubtileX']==[3*x+1,128] and station['SubtileY']==[3*y+1,128]
    assert station['ThingType']=='Object' and station['SubtypeStringID']==kind
    if kind=='ANVIL':
        assert abs(x-cx)==abs(y-cy)==2
    else:
        assert kind=='WORKSHOP_MACHINE' and max(abs(x-cx),abs(y-cy))<=1
for i,(kind,dx,dy) in enumerate(residents,9):
    worker = things[f'thing{i}']
    assert worker['ThingType']=='Creature' and worker['SubtypeStringID']==kind
    assert worker['Ownership']==0 and max(abs(dx),abs(dy))<=6
    assert worker['SubtileX'][0]==3*cx+1+dx and worker['SubtileY'][0]==3*cy+1+dy
    assert (dx%3,dy%3)!=(0,0)
print('Workshop verified. Eight meshes, four PBR sets, thirteen stations, four workers and intact stock archives.')
