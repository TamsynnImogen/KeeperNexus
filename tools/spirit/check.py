"""Validate the Spirit Chamber kit, its isolated game data and the stock assets."""
import filecmp
import struct

import numpy as np
from stage import BASE, game, SPIRIT, SPIRIT_WALL, root, cx, cy, small, walls, KITS
from tools.room_mesh_check import check_parts
from tools.room_pbr_stage import check_pbr

fx = game/'fxdata'
assert (game/'.corridor-test').is_file()
for room in ('portal','treasury') + KITS + ('spirit',):
    check_pbr(fx,room)
for name in ('extra-rooms.dat','work-rooms.dat','wfto-props.dat','rules.cfg','terrain.cfg'):
    assert filecmp.cmp(fx/name,BASE/'fxdata'/name,shallow=False), name
assert not (BASE/'fxdata/nexus-spirit.dat').exists()
assert not (BASE/'fxdata/spirit-pbr.ktx2').exists()
data = (fx/'nexus-spirit.dat').read_bytes()
assert data == (root/'art/spirit/mesh/nexus-spirit.dat').read_bytes()
assert data[:8] == b'KNSPIR01' and len(data) <= 256*1024
# Wall, low course, lantern, rings, wisp, bier, soul urn and candles.
materials = [{0,1,2,3,5,6,9,14},{0,1,3,14},{1,2,3,14},{3,4},{6,15},{0,1,7,8,9,3,14},{1,3,8,14},{11,12,13,3,14}]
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
    elif part < 5:
        # Lantern, rings and wisp stay on the centre subtile, the only one reserved.
        assert np.abs(xyz[:,:2]).max() <= 128, (part,np.abs(xyz[:,:2]).max())
    elif part in (5,6):
        # Bier and urn stand 210 out: the front stays in the reserved row.
        assert 210-y.max() >= 128 and 210-y.min() <= 292 and np.abs(x).max() <= 384, (part,y.min(),y.max())
    else:
        # Candles stand 236 out on both axes, inside the walled corner subtile.
        assert np.abs(xyz[:,:2]).max() <= 110, np.abs(xyz[:,:2]).max()
    offset += 10*vertices+7*faces

slabs = np.fromfile(game/'levels/nexus_sandbox/map30000.slb','<u2').reshape(85,85)
assert np.all(slabs[cy-2:cy+3,cx-2:cx+3] == SPIRIT)
for x,y in small:
    assert slabs[y,x] == SPIRIT
for x,y,kind in walls:
    assert slabs[y,x] == kind
assert 'ROOM_AVAILABLE(PLAYER0,SPIRIT_CHAMBER,1,1)' in (game/'levels/nexus_sandbox/map30000.txt').read_text()
print(f'Spirit Chamber verified. Eight meshes, four PBR sets, {25+len(small)} chamber slabs.')
