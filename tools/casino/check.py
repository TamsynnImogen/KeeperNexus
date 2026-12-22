"""Validate the Casino kit, its isolated game data and the stock assets."""
import filecmp
import struct

import numpy as np
from stage import BASE, game, CASINO, CASINO_WALL, root, cx, cy, small, walls, KITS
from tools.room_mesh_check import check_parts
from tools.room_pbr_stage import check_pbr

fx = game/'fxdata'
assert (game/'.corridor-test').is_file()
for room in ('portal','treasury') + KITS + ('casino',):
    check_pbr(fx,room)
for name in ('extra-rooms.dat','work-rooms.dat','wfto-props.dat','rules.cfg','terrain.cfg'):
    assert filecmp.cmp(fx/name,BASE/'fxdata'/name,shallow=False), name
assert not (BASE/'fxdata/nexus-casino-kit.dat').exists()
assert not (BASE/'fxdata/casino-pbr.ktx2').exists()
data = (fx/'nexus-casino-kit.dat').read_bytes()
assert data == (root/'art/casino/mesh/nexus-casino-kit.dat').read_bytes()
assert data[:8] == b'KNCASI01' and len(data) <= 512*1024
# Wall, low course, gaming table, roulette wheel, dice table, stool, open and
# shut payout chests and coin urn.
materials = [{0,1,5,6,8,9,10},{0,1,6,8,10},{2,3,6,8,9,10,11,15},{2,6,7,11,12,13,14},{2,3,6,8,11,12,14},
             {2,5,7,9},{5,6,7,8,10,15},{4,5,6,8,10,15},{5,6,7,8}]
check_parts(data,materials)
offset = 8
for part in range(9):
    vertices,faces,_ = struct.unpack_from('<HHH',data,offset)
    offset += 6
    xyz = np.frombuffer(data,dtype='<i2',count=5*vertices,offset=offset).reshape(-1,5)[:,:3].astype(int)
    x,y,z = xyz[:,0],xyz[:,1],xyz[:,2]
    if part < 2:
        # Panels sit 366 out and span one slab; the front stays 292 out or more.
        assert y.max() <= 74 and np.abs(x).max() <= 384, (part,y.max(),np.abs(x).max())
    elif part == 2:
        # The gaming table fills its slab.
        assert np.abs(xyz[:,:2]).max() <= 384, np.abs(xyz[:,:2]).max()
    elif part == 3:
        # The wheel turns inside the table's roulette bowl.
        assert np.hypot(x,y).max() <= 128, np.hypot(x,y).max()
    elif part == 4:
        # The dice table stands 210 out against a wall, or on a middle subtile.
        assert 210-y.max() >= 128 and 210-y.min() <= 292 and np.abs(xyz[:,:2]).max() <= 128, (y.min(),y.max())
    elif part == 5:
        # Stools stand 120 apart along a wall row, or 200 out beside a dice table.
        assert np.abs(xyz[:,:2]).max() <= 56, np.abs(xyz[:,:2]).max()
    elif part in (6,7):
        # The payout chest stands 295 out at the open edge, facing in: it stays inside the edge row.
        assert 295-y.max() >= 128 and 295-y.min() <= 384 and np.abs(x).max() <= 128, (part,y.min(),y.max())
    else:
        # The urn stands 236 out on both axes, inside the walled corner subtile.
        assert np.abs(xyz[:,:2]).max() <= 110, np.abs(xyz[:,:2]).max()
    offset += 10*vertices+7*faces

slabs = np.fromfile(game/'levels/nexus_sandbox/map30000.slb','<u2').reshape(85,85)
assert np.all(slabs[cy-2:cy+3,cx-2:cx+3] == CASINO)
for x,y in small:
    assert slabs[y,x] == CASINO
for x,y,kind in walls:
    assert slabs[y,x] == kind
assert 'ROOM_AVAILABLE(PLAYER0,CASINO,1,1)' in (game/'levels/nexus_sandbox/map30000.txt').read_text()
print(f'Casino verified. Nine meshes, four PBR sets, {25+len(small)} casino slabs.')
