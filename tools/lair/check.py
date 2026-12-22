"""Validate the Lair art, native occupants and unchanged creature beds."""
import filecmp
import tomllib
import numpy as np
from stage import BASE, OUT, LAIR, root, cx, cy, residents
from tools.room_mesh_check import check_parts
from tools.room_pbr_stage import check_pbr

game = OUT/'lair'
fx = game/'fxdata'
assert (game/'.corridor-test').is_file()
for room in ('portal','treasury','hatchery','lair'):
    check_pbr(fx,room)
for name in ('creature-lairs.dat','creature-lairs.ktx2','lair-and-pen.dat'):
    assert filecmp.cmp(fx/name,BASE/'fxdata'/name,shallow=False)
assert not (BASE/'fxdata/nexus-lair.dat').exists()
data = (fx/'nexus-lair.dat').read_bytes()
assert data == (root/'art/lair/mesh/nexus-lair.dat').read_bytes()
assert data[:8] == b'KNLAIR01' and len(data) <= 192*1024
check_parts(data,[{1,5,9,10,14},{1,5,9,10,11},{1,8,10},{5,7,9,14},{1,9,10}])
folder = game/'levels/nexus_sandbox'
slabs = np.fromfile(folder/'map30000.slb','<u2').reshape(85,85)
assert np.all(slabs[cy-2:cy+3,cx-2:cx+3] == LAIR)
with (folder/'map30000.tngfx').open('rb') as f:
    things = tomllib.load(f)
for i,(kind,dx,dy) in enumerate(residents,9):
    resident = things[f'thing{i}']
    assert resident['ThingType']=='Creature' and resident['SubtypeStringID']==kind
    assert resident['SubtileX'][0]==3*cx+1+dx and resident['SubtileY'][0]==3*cy+1+dy
print('Lair verified. Five furnishings and trim meshes, three PBR sets, four residents and unchanged creature bed pack.')
