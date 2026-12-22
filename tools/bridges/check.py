"""Validate the bridge kits, their isolated game data and the stock assets."""
import filecmp
import struct

import numpy as np
from stage import BASE, game, BRIDGE, root, layout, KITS
from tools.room_mesh_check import check_parts
from tools.room_pbr_stage import check_pbr

fx = game/'fxdata'
assert (game/'.corridor-test').is_file()
for room in KITS + ('bridges',):
    check_pbr(fx,room)
for name in ('bridge-kits.dat','bridge-materials.png','extra-rooms.dat','rules.cfg'):
    if (BASE/'fxdata'/name).exists():
        assert filecmp.cmp(fx/name,BASE/'fxdata'/name,shallow=False), name
assert not (BASE/'fxdata/nexus-bridges.dat').exists()
data = (fx/'nexus-bridges.dat').read_bytes()
assert data == (root/'art/bridges/mesh/nexus-bridges.dat').read_bytes()
assert data[:8] == b'KNBRDG01' and len(data) <= 768*1024
# Interior pieces are bare junction posts; the rest carry parapets.
oak = {0,1,4,5,6,9,10,14}
basalt = {0,1,7,9,10,11,12,13}
materials = [{4}] + [oak]*5 + [{0}] + [basalt]*5
# The decks map one whole texture across the slab, so check the atlas parts alone.
end = 8
for part in range(len(materials)):
    vertices, faces, _ = struct.unpack_from('<HHH',data,end)
    end += 6+10*vertices+7*faces
check_parts(data[:end], materials)
materials += [set(),set()]
offset = 8
for part in range(len(materials)):
    vertices, faces, _ = struct.unpack_from('<HHH',data,offset)
    offset += 6
    xyz = np.frombuffer(data,dtype='<i2',count=5*vertices,offset=offset).reshape(-1,5)[:,:3].astype(int)
    if part >= 12:
        # Each deck covers exactly one slab with its top at the walking height.
        assert np.abs(xyz[:,:2]).max() == 384 and xyz[:,2].max() == 0
    else:
        # Fittings stay off the walkway: inside the slab they keep to the outer subtile.
        inner = (np.abs(xyz[:,0]) < 250) & (np.abs(xyz[:,1]) < 250) & (xyz[:,2] > 0)
        isolated = part % 6 == 5
        assert isolated or not inner.any(), part
    offset += 10*vertices+7*faces

claimed, oak_slabs, basalt_slabs = layout()
slabs = np.fromfile(game/'levels/nexus_sandbox/map30000.slb','<u2').reshape(85,85)
for x,y in oak_slabs + basalt_slabs:
    assert slabs[y,x] == BRIDGE
for x,y in claimed:
    assert slabs[y,x] == 11
print(f'Bridges verified. Fourteen meshes, seven PBR sets, {len(oak_slabs)} oak and {len(basalt_slabs)} basalt slabs.')
