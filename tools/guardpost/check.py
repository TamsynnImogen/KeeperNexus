"""Validate the Guard Post kit, its isolated game data and the stock assets."""
import filecmp
import struct

import numpy as np
from stage import BASE, game, GUARDPOST, root, cx, cy, small, KITS
from tools.room_mesh_check import check_parts
from tools.room_pbr_stage import check_pbr

fx = game/'fxdata'
assert (game/'.corridor-test').is_file()
for room in ('portal','treasury') + KITS + ('guardpost',):
    check_pbr(fx,room)
for name in ('extra-rooms.dat','work-rooms.dat','wfto-props.dat','rules.cfg'):
    assert filecmp.cmp(fx/name,BASE/'fxdata'/name,shallow=False), name
assert not (BASE/'fxdata/nexus-guardpost.dat').exists()
assert not (BASE/'fxdata/guardpost-pbr.ktx2').exists()
data = (fx/'nexus-guardpost.dat').read_bytes()
assert data == (root/'art/guardpost/mesh/nexus-guardpost.dat').read_bytes()
assert data[:8] == b'KNGARD01' and len(data) <= 256*1024
# Pennant post, watch platform, alarm bell, crossbow rack, beacon basket,
# watch wall and low watch course.
materials = [
    {0,3,4,7,9,10,11,15}, {0,1,3,4,5,7,8,9,10,11,15},
    {0,3,4,5,6,8,9,11,12}, {0,3,4,5,6,8,9,11}, {0,3,8,9,11,13,14},
    {0,1,3,4,7,8,9,10,11,14,15}, {0,1,9},
]
check_parts(data,materials)
offset = 8
for part in range(len(materials)):
    vertices,faces,_ = struct.unpack_from('<HHH',data,offset)
    offset += 6
    xyz = np.frombuffer(data,dtype='<i2',count=5*vertices,offset=offset).reshape(-1,5)[:,:3].astype(int)
    low = xyz[:,2] < 300
    if part == 0:
        # Only the pennant arm overhangs the centre subtile, above head height.
        assert np.abs(xyz[low,:2]).max() <= 64 and np.abs(xyz[:,:2]).max() <= 200
    elif part == 1:
        # The base fills the centre subtile. Only the low steps reach the south
        # row (exported +y), and only by up to 240.
        high = xyz[:,2] > 70
        assert np.abs(xyz[high,:2]).max() <= 170 and xyz[:,1].max() <= 240
    elif part in (2,3):
        # Centred 300 units out. The back (exported -y) keeps within 84, the front within 128.
        assert np.abs(xyz[:,0]).max() <= 132 and xyz[:,1].min() >= -84 and xyz[:,1].max() <= 128
    elif part == 4:
        assert np.abs(xyz[:,:2]).max() <= 116
    else:
        # Wall panels sit 366 out. The front stays within 80 of that, so bells
        # and racks at 212 and beacons at 206 clear it. A panel spans one slab.
        assert xyz[:,1].max() <= 80 and np.abs(xyz[:,0]).max() <= 384
    offset += 10*vertices+7*faces

slabs = np.fromfile(game/'levels/nexus_sandbox/map30000.slb','<u2').reshape(85,85)
assert np.all(slabs[cy-2:cy+3,cx-2:cx+3] == GUARDPOST)
for x,y in small:
    assert slabs[y,x] == GUARDPOST
print(f'Guard Post verified. Seven meshes, four PBR sets, {25+len(small)} guard slabs.')
