"""Validate the Arena kit, its isolated game data and the stock assets."""
import filecmp
import struct

import numpy as np
from stage import BASE, game, ARENA, ARENA_WALL, root, cx, cy, small, walls, KITS
from tools.room_mesh_check import check_parts
from tools.room_pbr_stage import check_pbr

fx = game/'fxdata'
assert (game/'.corridor-test').is_file()
for room in ('portal','treasury') + KITS + ('arena',):
    check_pbr(fx,room)
for name in ('extra-rooms.dat','work-rooms.dat','wfto-props.dat','rules.cfg','terrain.cfg'):
    assert filecmp.cmp(fx/name,BASE/'fxdata'/name,shallow=False), name
assert not (BASE/'fxdata/nexus-arena.dat').exists()
assert not (BASE/'fxdata/arena-pbr.ktx2').exists()
data = (fx/'nexus-arena.dat').read_bytes()
assert data == (root/'art/arena/mesh/nexus-arena.dat').read_bytes()
assert data[:8] == b'KNAREN01' and len(data) <= 384*1024
# Gate gallery, wreath gallery, low course, bleachers, starting gate, gong and victory cup.
materials = [
    {0,1,2,3,6,9,13,14}, {0,1,2,3,6,9,13,14}, {0,1,6,9},
    {0,1,4,5,6,9}, {0,1,3,4,7,9,11}, {0,3,7,8,9,10}, {0,1,8,9,10},
    # Trapdoor coaming, ladder, portcullis, its frame, a trapdoor leaf and the winch.
    {3,4,9}, {3,4,5}, {3,9}, {1,3,7,9}, {3,4,5,9}, {3,4,7,9},
]
check_parts(data,materials)
offset = 8
for part in range(len(materials)):
    vertices,faces,_ = struct.unpack_from('<HHH',data,offset)
    offset += 6
    xyz = np.frombuffer(data,dtype='<i2',count=5*vertices,offset=offset).reshape(-1,5)[:,:3].astype(int)
    x,y = xyz[:,0],xyz[:,1]
    if part < 3:
        # Panels sit 366 out and span one slab. The front stays within 74 of
        # that (292 out), so the furniture behind the reserved row clears it.
        assert y.max() <= 74 and np.abs(x).max() <= 384
    elif part == 3:
        # Bleachers centre 208 out: the front stays in the reserved row (>= 128 out).
        assert 208-y.max() >= 128 and 208-y.min() <= 290 and np.abs(x).max() <= 340
    elif part in (4,5):
        # Gate and gong centre 232 out.
        assert 232-y.max() >= 128 and 232-y.min() <= 290 and np.abs(x).max() <= 200
    elif part == 6:
        # Corner cups stand 180 out on both axes.
        assert np.abs(xyz[:,:2]).max() <= 110
    elif part in (7,8):
        # Trapdoor and ladder stay inside the ladder slab and its rim neighbours.
        assert x.min() >= -200 and x.max() <= 384 and np.abs(y).max() <= 2*768
        assert xyz[:,2].min() >= -3*256
    elif part in (9,10):
        # Portcullis and frame span the shaft, one slab wide.
        assert np.abs(x).max() <= 384 and np.abs(y).max() <= 128
    elif part == 11:
        # The leaf hinges at the origin and covers half the shaft when shut.
        assert np.abs(x).max() <= 256 and y.min() >= -40 and y.max() <= 384 and np.abs(xyz[:,2]).max() <= 32
    else:
        # The winch turns about its axle: keep it within the frame's brackets.
        assert np.abs(x).max() <= 210 and np.abs(xyz[:,1:]).max() <= 64
    offset += 10*vertices+7*faces

slabs = np.fromfile(game/'levels/nexus_sandbox/map30000.slb','<u2').reshape(85,85)
assert np.all(slabs[cy-2:cy+3,cx-2:cx+3] == ARENA)
for x,y in small:
    assert slabs[y,x] == ARENA
for x,y,kind in walls:
    assert slabs[y,x] == kind
assert any(kind == ARENA_WALL for _,_,kind in walls)
assert 'ROOM_AVAILABLE(PLAYER0,ARENA,1,1)' in (game/'levels/nexus_sandbox/map30000.txt').read_text()
print(f'Arena verified. Thirteen meshes, five PBR sets, {25+len(small)} arena slabs.')
