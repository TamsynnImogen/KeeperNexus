"""Check the authored Training Room and its isolated game data."""
import filecmp
import struct
import tomllib
import numpy as np
from stage import BASE, game, TRAINING, root, cx, cy, residents, posts
from tools.room_mesh_check import check_parts
from tools.room_pbr_stage import check_pbr

fx = game/'fxdata'
assert (game/'.corridor-test').is_file()
for room in ('portal','treasury','hatchery','lair','library','training'):
    check_pbr(fx,room)
for name in ('archives-decor.dat','work-rooms.dat','creature-lairs.dat'):
    assert filecmp.cmp(fx/name, BASE/'fxdata'/name, shallow=False)
assert not (BASE/'fxdata/nexus-training.dat').exists()
data = (fx/'nexus-training.dat').read_bytes()
assert data == (root/'art/training/mesh/nexus-training.dat').read_bytes()
assert data[:8] == b'KNTRAI01' and len(data) <= 384*1024
materials = [
    {1,4,5,6,8,9,10,11}, {1,4,5,6,8,9,10,14}, {0,4,5,7}, {0,1,9}, {4,6,7,8,9,11},
    {0,1,6,8,9}, {0,1,6,8,9}, {6,7,8}, {4,5,6,9,12,13}, {5,6,8,9,10,12}, {7,10,12,13},
]
check_parts(data, materials)
offset = 8
for part in range(len(materials)):
    vertices, faces, _ = struct.unpack_from('<HHH',data,offset)
    offset += 6
    xyz = np.frombuffer(data,dtype='<i2',count=5*vertices,offset=offset).reshape(-1,5)[:,:3]
    if part == 4:
        # Rack centre is 204 units from the slab centre, inside the outer row.
        assert np.all((204-xyz[:,1]>=128) & (204-xyz[:,1]<384))
    if 5 <= part <= 7:
        assert np.max(np.abs(xyz[:,:2])) <= 128
    if part >= 8:
        assert np.min(xyz[:,2]) > 96 and np.max(xyz[:,2]) <= 540
    offset += 10*vertices+7*faces
folder = game/'levels/nexus_sandbox'
slabs = np.fromfile(folder/'map30000.slb','<u2').reshape(85,85)
assert np.all(slabs[cy-2:cy+3,cx-2:cx+3] == TRAINING)
with (folder/'map30000.tngfx').open('rb') as f:
    things = tomllib.load(f)
for i,(kind,dx,dy) in enumerate(residents,9):
    resident = things[f'thing{i}']
    assert resident['ThingType']=='Creature' and resident['SubtypeStringID']==kind
    assert resident['SubtileX'][0]==3*cx+1+dx and resident['SubtileY'][0]==3*cy+1+dy
assert things['common']['ThingsCount'] == 9+len(residents)+len(posts)
for i,(x,y) in enumerate(posts,9+len(residents)):
    post = things[f'thing{i}']
    assert post['ThingType']=='Object' and post['SubtypeStringID']=='TRAINING_POST'
    assert post['Ownership']==0 and post['ParentTile']==85*y+x
    assert post['SubtileX']==[3*x+1,96] and post['SubtileY']==[3*y+1,128]
    assert post['SubtileZ']==[1,0]
    assert np.all(slabs[y-1:y+2,x-1:x+2] == TRAINING)
print('Training Room verified. Eleven meshes, four PBR sets, nine posts, four trainees and intact stock archives.')
