"""Check the chamber meshes, their clearances and native station assignments."""
import filecmp
import struct
import tomllib
import numpy as np
from stage import BASE, game, TORTURE, HEROES, root, cx, cy, residents
from tools.room_mesh_check import check_parts
from tools.room_pbr_stage import check_pbr

fx = game/'fxdata'
assert (game/'.corridor-test').is_file()
for room in ('portal','treasury','hatchery','lair','library','training','prison','torture'):
    check_pbr(fx,room)
for name in ('extra-rooms.dat','work-rooms.dat','wfto-props.dat','models/wfto-torture.ktx2'):
    assert filecmp.cmp(fx/name,BASE/'fxdata'/name,shallow=False)
assert not (BASE/'fxdata/nexus-torture.dat').exists()
data = (fx/'nexus-torture.dat').read_bytes()
assert data == (root/'art/torture/mesh/nexus-torture.dat').read_bytes()
assert data[:8] == b'KNTORT01' and len(data) <= 384*1024
materials = [
    {0,1,2,3,4,5,8,9,10,11,12}, {0,1,2,3,4,5,8,9,10,11,14,15}, {0,1,4,5,10},
    {0,1,10}, {6,7,8,9,10,11,13}, {8,9,10,11,14,15}, {0,8,9,10,15}, {3,8,15},
]
check_parts(data, materials)
offset = 8
for part in range(len(materials)):
    vertices, faces, _ = struct.unpack_from('<HHH',data,offset)
    offset += 6
    xyz = np.frombuffer(data,dtype='<i2',count=5*vertices,offset=offset).reshape(-1,5)[:,:3]
    if part in (0,1,2,4):
        # North wall in local coordinates. Other walls rotate in quarter turns.
        distance = 218 if part == 4 else 362
        assert distance - xyz[:,1].max() >= 128
        assert np.max(np.abs(xyz[:,0])) <= 384
    if part in (3,5):
        assert np.max(np.abs(xyz[:,:2])) <= 128
    if part == 6:
        # Tile covers the circular aperture even between polygon vertices.
        rim = np.unique(xyz[xyz[:,2]==xyz[:,2].min(),:2],axis=0).astype(float)
        assert len(rim) == 32 and np.linalg.norm(rim,axis=1).max() < 238
        rim = rim[np.argsort(np.arctan2(rim[:,1],rim[:,0]))]
        edge = np.roll(rim,-1,axis=0)-rim
        clearance = (rim[:,0]*edge[:,1]-rim[:,1]*edge[:,0])/np.linalg.norm(edge,axis=1)
        assert clearance.min() > .299*768
    if part == 7:
        assert xyz[:,2].min() < -816-40 and xyz[:,2].max() <= 0
    offset += 10*vertices+7*faces

folder = game/'levels/nexus_sandbox'
slabs = np.fromfile(folder/'map30000.slb','<u2').reshape(85,85)
assert np.all(slabs[cy-2:cy+3,cx-2:cx+3] == TORTURE)
with (folder/'map30000.tngfx').open('rb') as f:
    things = tomllib.load(f)
first = 9+len(residents)
assert things['common']['ThingsCount'] == first+25
for i,(kind,dx,dy) in enumerate(residents,9):
    inmate = things[f'thing{i}']
    assert inmate['ThingType']=='Creature' and inmate['SubtypeStringID']==kind
    assert inmate['Ownership']==HEROES
    assert inmate['SubtileX'][0]==3*cx+1+dx and inmate['SubtileY'][0]==3*cy+1+dy
for i in range(25):
    marker = things[f'thing{first+i}']
    dx,dy = i%5-2,i//5-2
    x,y = cx+dx,cy+dy
    assert marker['ParentTile']==85*y+x and marker['Ownership']==0
    assert marker['SubtileX']==[3*x+1,128] and marker['SubtileY']==[3*y+1,128]
    assert marker['SubtypeStringID']==('TORTURER' if max(abs(dx),abs(dy))<2 else 'TORTURE_SPIKE')
print('Chamber verified. Eight meshes, four PBR sets, nine lifts, four heroes and intact stock props.')
