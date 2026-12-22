"""Check the authored Prison and the native captivity gallery."""
import filecmp
import struct
import tomllib
import numpy as np
from stage import BASE, game, PRISON, HEROES, root, cx, cy, residents
from tools.room_mesh_check import check_parts
from tools.room_pbr_stage import check_pbr

fx = game/'fxdata'
assert (game/'.corridor-test').is_file()
for room in ('portal','treasury','hatchery','lair','library','training','prison'):
    check_pbr(fx,room)
for name in ('extra-rooms.dat','work-rooms.dat','creature-lairs.dat'):
    assert filecmp.cmp(fx/name, BASE/'fxdata'/name, shallow=False)
assert not (BASE/'fxdata/nexus-prison.dat').exists()
data = (fx/'nexus-prison.dat').read_bytes()
assert data == (root/'art/prison/mesh/nexus-prison.dat').read_bytes()
assert data[:8] == b'KNPRIS01' and len(data) <= 384*1024
materials = [
    {0,1,3,4,5,8,9,10,11}, {0,1,4,5,8,10,14}, {0,1,5,8}, {0,1,2,4,5,8,10}, {0,1,2,4,5,8,10},
    {1,4,5,8,9,11}, {1,4,5,8,9,10,11}, {1,4,5,8,9,11}, {5,6,7,11,12,13},
    {5,6,7,8,15}, {0,4,5,8,9}, {3,4,5,8,9,11},
]
check_parts(data, materials)
offset = 8
for part in range(len(materials)):
    vertices, faces, _ = struct.unpack_from('<HHH',data,offset)
    offset += 6
    xyz = np.frombuffer(data,dtype='<i2',count=5*vertices,offset=offset).reshape(-1,5)[:,:3]
    if part in (3,4,7,9):
        assert np.max(np.abs(xyz[:,:2])) <= 128
    if part in (5,6):
        assert np.max(np.abs(xyz[:,0])) <= 384 and np.max(np.abs(xyz[:,1])) <= 128
    if part == 6:
        # The lintel clears the walking area and posts stand outside the gate.
        assert np.min(np.abs(xyz[xyz[:,2]<450,0])) >= 128
    if part == 8:
        assert np.max(np.abs(xyz[:,0])) <= 256 and np.max(np.abs(xyz[:,1])) <= 128
    if part == 11:
        # Open panel travels 1.12 subtiles sideways, leaving the gate clear.
        assert xyz[:,0].min()+round(1.12*256) >= 128
    offset += 10*vertices+7*faces
folder = game/'levels/nexus_sandbox'
slabs = np.fromfile(folder/'map30000.slb','<u2').reshape(85,85)
assert np.all(slabs[cy-2:cy+3,cx-2:cx+3] == PRISON)
with (folder/'map30000.tngfx').open('rb') as f:
    things = tomllib.load(f)
assert things['common']['ThingsCount'] == 9+len(residents)
for i,(kind,dx,dy) in enumerate(residents,9):
    inmate = things[f'thing{i}']
    assert inmate['ThingType']=='Creature' and inmate['SubtypeStringID']==kind
    assert inmate['Ownership']==HEROES and max(abs(dx),abs(dy)) < 4
    assert inmate['SubtileX'][0]==3*cx+1+dx and inmate['SubtileY'][0]==3*cy+1+dy
print('Prison verified. Twelve meshes, sliding gate clearance, four PBR sets, four heroes and intact stock archives.')
