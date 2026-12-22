"""Validate the Graveyard geometry, burial markers and imp gallery."""
import filecmp
import struct
import tomllib

import numpy as np
from stage import BASE, game, GRAVEYARD, root, cx, cy, residents, bodies
from tools.room_mesh_check import check_parts
from tools.room_pbr_stage import check_pbr

fx = game/'fxdata'
assert (game/'.corridor-test').is_file()
for room in ('portal','treasury','hatchery','lair','library','training','prison','torture','workshop','scavenger','temple','graveyard'):
    check_pbr(fx,room)
for name in ('extra-rooms.dat','work-rooms.dat','wfto-props.dat','rules.cfg','models/imp.knm','models/vampire.knm'):
    assert filecmp.cmp(fx/name,BASE/'fxdata'/name,shallow=False)
assert not (BASE/'fxdata/nexus-graveyard.dat').exists()
data = (fx/'nexus-graveyard.dat').read_bytes()
assert data == (root/'art/graveyard/mesh/nexus-graveyard.dat').read_bytes()
assert data[:8] == b'KNGRAV01' and len(data) <= 384*1024
materials = [
    {0,1,2,3,4,5,6,7,8,10,11,13,14}, {0,1,4,5,10}, {0,1,10},
    {1,2,3,4,5,8,10,11}, {1,2,3,4,5,8,10,11}, {0,1,2,3,4,5,8,10,11},
    {0,1,2,4,5,8,9,10}, {0,1,2}, {1,2,3,4,5,6,7,8,9,10,11,13,14},
]
check_parts(data,materials)
offset = 8
for part in range(len(materials)):
    vertices,faces,_ = struct.unpack_from('<HHH',data,offset)
    offset += 6
    xyz = np.frombuffer(data,dtype='<i2',count=5*vertices,offset=offset).reshape(-1,5)[:,:3]
    if part < 2:
        assert 366-xyz[:,1].max() >= 128 and np.abs(xyz[:,0]).max() <= 384
    else:
        # Chest tombs are one by three, rails three by one, vault three by three.
        assert np.abs(xyz[:,0]).max() <= (384 if part in (6,7,8) else 128)
        assert np.abs(xyz[:,1]).max() <= (384 if part in (5,7,8) else 128)
    offset += 10*vertices+7*faces

folder = game/'levels/nexus_sandbox'
slabs = np.fromfile(folder/'map30000.slb','<u2').reshape(85,85)
assert np.all(slabs[cy-2:cy+3,cx-2:cx+3] == GRAVEYARD)
with (folder/'map30000.tngfx').open('rb') as f:
    things = tomllib.load(f)
assert len(residents)==4 and things['common']['ThingsCount']==38
for i,(kind,dx,dy) in enumerate(residents,9):
    imp = things[f'thing{i}']
    assert imp['ThingType']=='Creature' and imp['SubtypeStringID']==kind=='IMP'
    assert imp['Ownership']==0 and max(abs(dx),abs(dy))==5
    assert imp['SubtileX'][0]==3*cx+1+dx and imp['SubtileY'][0]==3*cy+1+dy
plots = {(cx+x,cy+y) for x in range(-2,3) for y in range(-2,3)}
for i in range(13,38):
    obj = things[f'thing{i}']
    x,y = obj['SubtileX'][0]//3,obj['SubtileY'][0]//3
    assert obj['Ownership']==0 and obj['ParentTile']==85*y+x
    assert obj['ThingType']=='Object' and obj['SubtypeStringID']=='GRAVE_STONE'
    assert obj['SubtileX']==[3*x+1,128] and obj['SubtileY']==[3*y+1,128]
    plots.remove((x,y))
level = (folder/'map30000.lua').read_text()
assert len(set((dx,dy) for kind,dx,dy in bodies))==level.count('AddCorpseToLevel(')==10
for kind,dx,dy in bodies:
    x,y=3*cx+1+dx,3*cy+1+dy
    assert slabs[y//3,x//3]==11
    assert f'AddCorpseToLevel("{kind}", {{stl_x={x}, stl_y={y}}}, 1)' in level
print('Graveyard verified. Nine meshes, four PBR sets, 25 plots, ten bodies and unchanged rules.')
