"""Validate the Alchemy Lab kit, its isolated game data and the stock assets."""
import filecmp
import struct

import numpy as np
from stage import BASE, game, ALCHEMY, ALCHEMY_WALL, root, cx, cy, small, walls, KITS
from tools.room_mesh_check import check_parts
from tools.room_pbr_stage import check_pbr

fx = game/'fxdata'
assert (game/'.corridor-test').is_file()
for room in ('portal','treasury') + KITS + ('alchemy',):
    check_pbr(fx,room)
for name in ('extra-rooms.dat','work-rooms.dat','wfto-props.dat','rules.cfg','terrain.cfg'):
    assert filecmp.cmp(fx/name,BASE/'fxdata'/name,shallow=False), name
assert not (BASE/'fxdata/nexus-alchemy.dat').exists()
assert not (BASE/'fxdata/alchemy-pbr.ktx2').exists()
data = (fx/'nexus-alchemy.dat').read_bytes()
assert data == (root/'art/alchemy/mesh/nexus-alchemy.dat').read_bytes()
assert data[:8] == b'KNALCH01' and len(data) <= 256*1024
# Lab wall, low course, cauldron, bench, potion rack, and mortar and pestle.
materials = [
    {0,1,3,4,7,8,9,11,12,15}, {0,1,3,7,9},
    {6,7,8,9,11,13,14}, {3,4,5,6,7,8,9,10,11,12,15},
    {4,5,9,11,12,15}, {0,1,2,3,9},
]
check_parts(data,materials)
offset = 8
for part in range(len(materials)):
    vertices,faces,_ = struct.unpack_from('<HHH',data,offset)
    offset += 6
    xyz = np.frombuffer(data,dtype='<i2',count=5*vertices,offset=offset).reshape(-1,5)[:,:3].astype(int)
    x,y = xyz[:,0],xyz[:,1]
    if part < 2:
        # Panels sit 366 out and span one slab. The front stays within 92 of
        # that, so the bench at 206, the rack at 232 and the mortar clear it.
        assert y.max() <= 92 and np.abs(x).max() <= 384
    elif part == 2:
        # The cauldron keeps to the centre subtile and its four neighbours.
        assert np.hypot(x,y).max() <= 186
    elif part == 3:
        # Bench centre 206 out: the front stays in the reserved row (>= 128 out)
        # and the back clears the wall panel front (366-92 = 274).
        assert 206-y.max() >= 128 and 206-y.min() <= 274 and np.abs(x).max() <= 300
    elif part == 4:
        # One subtile wide, so it also stands free on the inner ring.
        assert np.abs(xyz[:,:2]).max() <= 128 and 232-y.min() <= 274
    else:
        # Corner mortars stand 180 out on both axes.
        assert np.abs(xyz[:,:2]).max() <= 94
    offset += 10*vertices+7*faces

slabs = np.fromfile(game/'levels/nexus_sandbox/map30000.slb','<u2').reshape(85,85)
assert np.all(slabs[cy-2:cy+3,cx-2:cx+3] == ALCHEMY)
for x,y in small:
    assert slabs[y,x] == ALCHEMY
for x,y,kind in walls:
    assert slabs[y,x] == kind
assert any(kind == ALCHEMY_WALL for _,_,kind in walls)
assert 'ROOM_AVAILABLE(PLAYER0,ALCHEMY_LAB,1,1)' in (game/'levels/nexus_sandbox/map30000.txt').read_text()
print(f'Alchemy Lab verified. Six meshes, four PBR sets, {25+len(small)} lab slabs.')
