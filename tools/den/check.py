"""Validate the Beast Den kit, its isolated game data and the stock assets."""
import filecmp
import struct

import numpy as np
from stage import BASE, game, DEN, DEN_WALL, root, cx, cy, small, walls, KITS
from tools.room_mesh_check import check_parts
from tools.room_pbr_stage import check_pbr

fx = game/'fxdata'
assert (game/'.corridor-test').is_file()
for room in ('portal','treasury') + KITS + ('den',):
    check_pbr(fx,room)
for name in ('extra-rooms.dat','work-rooms.dat','wfto-props.dat','rules.cfg','terrain.cfg'):
    assert filecmp.cmp(fx/name,BASE/'fxdata'/name,shallow=False), name
assert not (BASE/'fxdata/nexus-den.dat').exists()
assert not (BASE/'fxdata/den-pbr.ktx2').exists()
data = (fx/'nexus-den.dat').read_bytes()
assert data == (root/'art/den/mesh/nexus-den.dat').read_bytes()
assert data[:8] == b'KNBDEN01' and len(data) <= 256*1024
# Den wall, low course, burrow, hatch leaf, nest, trough, scratching post and stake.
materials = [{0,1,3,4,7,8,9,14},{0,1,9,14},{0,1,3,4,6,7,8,9,10},{3,4,5,7},{0,2,4,5,9,12,13},{0,1,8,9,15},{0,1,4,5,8,9,11,14},{4,11}]
check_parts(data,materials)
offset = 8
for part in range(8):
    vertices,faces,_ = struct.unpack_from('<HHH',data,offset)
    offset += 6
    xyz = np.frombuffer(data,dtype='<i2',count=5*vertices,offset=offset).reshape(-1,5)[:,:3].astype(int)
    x,y,z = xyz[:,0],xyz[:,1],xyz[:,2]
    if part < 2:
        # Panels sit 366 out and span one slab; the front stays 292 out or more.
        assert y.max() <= 74 and np.abs(x).max() <= 384, (part,y.max(),np.abs(x).max())
    elif part == 2:
        # The burrow fills the centre slab. Roots hang one step down the
        # shaft. Anything between the rim teeth and head height stands in the
        # corner subtiles, leaving the four sides and the mouth open.
        assert np.abs(xyz[:,:2]).max() <= 384 and z.min() >= -256, (np.abs(xyz[:,:2]).max(),z.min())
        mid = (z > 80) & (z < 256)
        assert np.all((np.abs(x[mid]) >= 120) & (np.abs(y[mid]) >= 120)), 'tusk over a walkable subtile'
        # Rim stones and teeth stay outside the hatch, which spans 126 each way.
        low = (z > 12) & (z <= 80)
        assert np.all(np.maximum(np.abs(x[low]),np.abs(y[low])) >= 126), 'tooth over the hatch'
    elif part == 3:
        # The leaf hinges at the origin and covers half the mouth when shut.
        assert np.abs(x).max() <= 128 and y.min() >= 0 and y.max() <= 130 and z.max() <= 40, (np.abs(x).max(),y.max(),z.max())
    elif part == 4:
        # The nest is drawn at .82 scale 236 from the centre on both axes.
        assert np.abs(xyz[:,:2]).max()*.82 <= 200
    elif part in (5,6):
        # Trough and post stand 210 out: the front stays in the reserved row.
        assert 210-y.max() >= 128 and 210-y.min() <= 292 and np.abs(x).max() <= 384, (part,y.min(),y.max())
    else:
        assert np.abs(xyz[:,:2]).max() <= 40
    offset += 10*vertices+7*faces

slabs = np.fromfile(game/'levels/nexus_sandbox/map30000.slb','<u2').reshape(85,85)
assert np.all(slabs[cy-2:cy+3,cx-2:cx+3] == DEN)
for x,y in small:
    assert slabs[y,x] == DEN
for x,y,kind in walls:
    assert slabs[y,x] == kind
assert 'ROOM_AVAILABLE(PLAYER0,BEAST_DEN,1,1)' in (game/'levels/nexus_sandbox/map30000.txt').read_text()
print(f'Beast Den verified. Eight meshes, four PBR sets, {25+len(small)} den slabs.')
