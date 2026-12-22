"""Validate the Barracks geometry, its isolated game data and the stock assets."""
import filecmp
import struct
import tomllib

import numpy as np
from stage import BASE, game, BARRACKS, root, cx, cy, residents
from tools.room_mesh_check import check_parts
from tools.room_pbr_stage import check_pbr

fx = game/'fxdata'
assert (game/'.corridor-test').is_file()
for room in ('portal','treasury','hatchery','lair','library','training','prison','torture',
             'workshop','scavenger','temple','graveyard','barracks'):
    check_pbr(fx,room)
for name in ('extra-rooms.dat','work-rooms.dat','wfto-props.dat','rules.cfg'):
    assert filecmp.cmp(fx/name,BASE/'fxdata'/name,shallow=False)
assert not (BASE/'fxdata/nexus-barracks.dat').exists()
assert not (BASE/'fxdata/barracks-pbr.ktx2').exists()
data = (fx/'nexus-barracks.dat').read_bytes()
assert data == (root/'art/barracks/mesh/nexus-barracks.dat').read_bytes()
assert data[:8] == b'KNBARR01' and len(data) <= 384*1024
# Wall, low course, pier, command table, standard, spear rack and kit chest.
materials = [
    {0,1,3,4,7,8,9,10,11,15}, {0,1,9,10}, {0,1,3,8,9,10},
    {4,7,8,9,10,11,12,13,14,15}, {0,4,7,9,10,15},
    {3,4,7,8,9,10,11}, {4,5,6,7,9,10,11,15},
]
check_parts(data,materials)
offset = 8
for part in range(len(materials)):
    vertices,faces,_ = struct.unpack_from('<HHH',data,offset)
    offset += 6
    xyz = np.frombuffer(data,dtype='<i2',count=5*vertices,offset=offset).reshape(-1,5)[:,:3].astype(int)
    if part < 2:
        # Wall panels stay inside the slab edge and the reserved outer row.
        assert 366-xyz[:,1].max() >= 128 and np.abs(xyz[:,0]).max() <= 384
    elif part == 3:
        # The hex table sits on the centre subtile and its four neighbours.
        assert np.abs(xyz[:,:2]).max() <= 384
        assert np.all(np.minimum(abs(xyz[:,0]),abs(xyz[:,1])) <= 128)
    elif part == 4:
        # Only the crossbar and banner, above head height, overhang the subtile.
        low = xyz[:,2] < 450
        assert np.abs(xyz[low,:2]).max() <= 128 and np.abs(xyz[:,:2]).max() <= 200
    elif part == 6:
        assert np.abs(xyz[:,:2]).max() <= 128
    elif part == 5:
        # Rack centre is 240 units from the slab centre, against the wall face.
        assert np.all((240-xyz[:,1] >= 128) & (240-xyz[:,1] < 330))
    offset += 10*vertices+7*faces

folder = game/'levels/nexus_sandbox'
slabs = np.fromfile(folder/'map30000.slb','<u2').reshape(85,85)
assert np.all(slabs[cy-2:cy+3,cx-2:cx+3] == BARRACKS)
with (folder/'map30000.tngfx').open('rb') as f:
    things = tomllib.load(f)
assert things['common']['ThingsCount'] == 9+len(residents)
for i,(kind,dx,dy) in enumerate(residents,9):
    resident = things[f'thing{i}']
    assert resident['ThingType']=='Creature' and resident['SubtypeStringID']==kind
    x,y = 3*cx+1+dx,3*cy+1+dy
    assert resident['SubtileX'][0]==x and resident['SubtileY'][0]==y
    assert slabs[y//3,x//3] != BARRACKS
assert 'ROOM_AVAILABLE(PLAYER0,BARRACKS,1,1)' in (folder/'map30000.txt').read_text()
print('Barracks verified. Seven meshes, four PBR sets, four recruits and unchanged stock assets.')
