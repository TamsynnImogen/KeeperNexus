"""Check the authored Library and its isolated game data."""
import filecmp
import struct
import tomllib
import numpy as np
from stage import BASE, game, LIBRARY, root, cx, cy, residents
from tools.room_mesh_check import check_parts
from tools.room_pbr_stage import check_pbr

fx = game/'fxdata'
assert (game/'.corridor-test').is_file()
for room in ('portal','treasury','hatchery','lair','library'):
    check_pbr(fx,room)
for name in ('archives-decor.dat','work-rooms.dat','creature-lairs.dat'):
    assert filecmp.cmp(fx/name, BASE/'fxdata'/name, shallow=False)
assert not (BASE/'fxdata/nexus-library.dat').exists()
data = (fx/'nexus-library.dat').read_bytes()
assert data == (root/'art/library/mesh/nexus-library.dat').read_bytes()
assert data[:8] == b'KNLIBR02' and len(data) <= 384*1024
check_parts(data,[{2,4,9,10},{2,9,10,14},{1,9,10},{9,10,13,14},{2,9,11},{9,13},{1,2,9,10},{9,11,13},{9,11,13}])
# Research piles grow upwards while keeping a single subtile footprint.
offset = 8
heights = []
for part in range(9):
    vertices, faces, _ = struct.unpack_from('<HHH',data,offset)
    offset += 6
    if part in (5,7,8):
        xyz = np.frombuffer(data,dtype='<i2',count=5*vertices,offset=offset).reshape(-1,5)[:,:3]
        assert np.max(np.abs(xyz[:,:2])) <= 128
        heights.append(xyz[:,2].max())
    offset += 10*vertices+7*faces
assert 0 < heights[0] < heights[1] < heights[2]
folder = game/'levels/nexus_sandbox'
slabs = np.fromfile(folder/'map30000.slb','<u2').reshape(85,85)
assert np.all(slabs[cy-2:cy+3,cx-2:cx+3] == LIBRARY)
with (folder/'map30000.tngfx').open('rb') as f:
    things = tomllib.load(f)
for i,(kind,dx,dy) in enumerate(residents,9):
    resident = things[f'thing{i}']
    assert resident['ThingType']=='Creature' and resident['SubtypeStringID']==kind
    assert resident['SubtileX'][0]==3*cx+1+dx and resident['SubtileY'][0]==3*cy+1+dy
print('Library verified. Nine meshes, four PBR sets, three researchers and intact stock archives.')
