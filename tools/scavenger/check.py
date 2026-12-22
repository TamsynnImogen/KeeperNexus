"""Validate the Scavenger Room geometry, staged art and Hell Hound gallery."""
import filecmp
import struct
import tomllib

import numpy as np
from stage import BASE, game, SCAVENGER, root, cx, cy, residents
from tools.room_mesh_check import check_parts
from tools.room_pbr_stage import check_pbr

fx = game/'fxdata'
assert (game/'.corridor-test').is_file()
for room in ('portal','treasury','hatchery','lair','library','training','prison','torture','workshop','scavenger'):
    check_pbr(fx,room)
for name in ('extra-rooms.dat','work-rooms.dat','wfto-props.dat','models/hell_hound.knm'):
    assert filecmp.cmp(fx/name,BASE/'fxdata'/name,shallow=False)
assert not (BASE/'fxdata/nexus-scavenger.dat').exists()
data = (fx/'nexus-scavenger.dat').read_bytes()
assert data == (root/'art/scavenger/mesh/nexus-scavenger.dat').read_bytes()
assert data[:8] == b'KNSCAV01' and len(data) <= 384*1024
materials = [
    {0,1,2,3,4,8,9,10,11,15}, {0,1,2,4,10}, {0,1,2,10},
    {0,1,2,4,8,9,10,11,13,14,15}, {0,1,8,9,10,11}, {1,4,9,12,13,14}, {0,4,7,9},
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
        # The horn plinth and chime frames span three subtiles, other props one.
        assert np.abs(xyz[:,0]).max() <= (384 if part in (3,4) else 128)
        assert np.abs(xyz[:,1]).max() <= 128
    offset += 10*vertices+7*faces

folder = game/'levels/nexus_sandbox'
slabs = np.fromfile(folder/'map30000.slb','<u2').reshape(85,85)
assert np.all(slabs[cy-2:cy+3,cx-2:cx+3] == SCAVENGER)
with (folder/'map30000.tngfx').open('rb') as f:
    things = tomllib.load(f)
assert len(residents)==4 and things['common']['ThingsCount']==26
for i,(kind,dx,dy) in enumerate(residents,9):
    worker = things[f'thing{i}']
    assert worker['ThingType']=='Creature' and worker['SubtypeStringID']==kind=='HELL_HOUND'
    assert worker['Ownership']==0
    assert worker['SubtileX'][0]==3*cx+1+dx and worker['SubtileY'][0]==3*cy+1+dy
    assert max(abs(dx),abs(dy))<=6 and dy!=-3 and (dx%3,dy%3)!=(0,0)
expected = {(x,y):'SCAVENGE_EYE' for x in (-1,0,1) for y in (-1,0,1)}
expected.update({(x,y):'TORCH' for x in (-2,2) for y in (-2,2)})
for i in range(13,26):
    obj = things[f'thing{i}']
    x,y = obj['SubtileX'][0]//3,obj['SubtileY'][0]//3
    assert obj['Ownership']==0 and obj['ParentTile']==85*y+x
    assert obj['ThingType']=='Object' and obj['SubtypeStringID']==expected.pop((x-cx,y-cy))
script = (folder/'map30000.txt').read_text()
assert 'ADD_CREATURE_TO_POOL(HELL_HOUND,6)' in script and 'ADD_CREATURE_TO_PIT(HELL_HOUND,6)' not in script
stats = (game/'creatrs/hell_hound.cfg').read_text()
assert 'PrimaryJobs = SCAVENGE' in stats and 'ScavengeRequirement = 1200' in stats
assert 'PrimaryJobs = SEEK_THE_ENEMY' in (BASE/'creatrs/hell_hound.cfg').read_text()
print('Scavenger Room verified. Seven meshes, four PBR sets, four Hell Hounds, six recruits and intact stock archives.')
