"""Validate the Tavern kit, its isolated game data and the stock assets."""
import filecmp
import struct

import numpy as np
from stage import BASE, game, TAVERN, TAVERN_WALL, root, cx, cy, small, walls, KITS
from tools.room_mesh_check import check_parts
from tools.room_pbr_stage import check_pbr

fx = game/'fxdata'
assert (game/'.corridor-test').is_file()
for room in ('portal','treasury') + KITS + ('tavern',):
    check_pbr(fx,room)
for name in ('extra-rooms.dat','work-rooms.dat','wfto-props.dat','rules.cfg','terrain.cfg'):
    assert filecmp.cmp(fx/name,BASE/'fxdata'/name,shallow=False), name
assert not (BASE/'fxdata/nexus-tavern.dat').exists()
assert not (BASE/'fxdata/tavern-pbr.ktx2').exists()
data = (fx/'nexus-tavern.dat').read_bytes()
assert data == (root/'art/tavern/mesh/nexus-tavern.dat').read_bytes()
assert data[:8] == b'KNTAVR01' and len(data) <= 512*1024
# Wall, low course, oven, table with stools, bench, keg rack and bread basket with a sack.
materials = [{0,1,2,3,4,6,7,9,10,11,15},{0,1,7,10},{0,1,3,5,7,8,10,12,13},{2,3,4,5,6,7,9,10,13,14},
             {2,3,4,7,10},{2,4,6,7,10},{2,3,9,13}]
check_parts(data,materials)
offset = 8
for part in range(7):
    vertices,faces,_ = struct.unpack_from('<HHH',data,offset)
    offset += 6
    xyz = np.frombuffer(data,dtype='<i2',count=5*vertices,offset=offset).reshape(-1,5)[:,:3].astype(int)
    x,y,z = xyz[:,0],xyz[:,1],xyz[:,2]
    if part < 2:
        # Panels sit 366 out and span one slab; the front stays 292 out or more.
        assert y.max() <= 74 and np.abs(x).max() <= 384, (part,y.max(),np.abs(x).max())
    elif part == 2:
        # The oven fills its slab.
        assert np.abs(xyz[:,:2]).max() <= 384, np.abs(xyz[:,:2]).max()
    elif part == 3:
        # The table and stools keep to the reserved plus of five subtiles, out of the corner ones.
        assert np.abs(xyz[:,:2]).max() <= 384 and np.all(np.abs(xyz[:,:2]).min(1) <= 128), np.abs(xyz[:,:2]).max()
    elif part < 6:
        # Bench and keg stand 210 out: the front stays in the reserved row.
        assert 210-y.max() >= 128 and 210-y.min() <= 292 and np.abs(x).max() <= 384, (part,y.min(),y.max())
    else:
        # The basket stands 236 out on both axes, inside the walled corner subtile.
        assert np.abs(xyz[:,:2]).max() <= 110, np.abs(xyz[:,:2]).max()
    offset += 10*vertices+7*faces

slabs = np.fromfile(game/'levels/nexus_sandbox/map30000.slb','<u2').reshape(85,85)
assert np.all(slabs[cy-2:cy+3,cx-2:cx+3] == TAVERN)
for x,y in small:
    assert slabs[y,x] == TAVERN
for x,y,kind in walls:
    assert slabs[y,x] == kind
assert 'ROOM_AVAILABLE(PLAYER0,TAVERN,1,1)' in (game/'levels/nexus_sandbox/map30000.txt').read_text()
print(f'Tavern verified. Seven meshes, four PBR sets, {25+len(small)} tavern slabs.')
