"""Check the shipped Hatchery, food models and isolated demonstration."""
from pathlib import Path
import tomllib
import numpy as np
from stage import root, BASE, OUT, flock, cx, cy, GARDEN

game = OUT/'hatchery'
fx = game/'fxdata'
from tools.room_pbr_stage import check_pbr
check_pbr(fx,'portal')
check_pbr(fx,'treasury')
check_pbr(fx,'hatchery')
data = (fx/'nexus-hatchery.dat').read_bytes()
assert (game/'.corridor-test').is_file()
assert data == (root/'art/hatchery/mesh/nexus-hatchery.dat').read_bytes()
assert data[:8] == b'KNHATCH1' and len(data) <= 512*1024
assert (fx/'heart-pbr.ktx2').is_file() and (fx/'heart-v1.flag').is_file()
assert (fx/'treasury.dat').read_bytes() == (BASE/'fxdata/treasury.dat').read_bytes()
assert not (BASE/'fxdata/nexus-hatchery.dat').exists()
from tools.room_mesh_check import check_parts
check_parts(data, [{1,4,8,10,12,14},{4,9,10},{1,2,8},{1,6,7,9},{0,8,11},
                                 {1,2,12},{1,2,9,12},{1,8,15},{1,2,9}])
with (game/'levels/nexus_sandbox/map30000.tngfx').open('rb') as f:
    things = tomllib.load(f)
models = [things['thing'+str(i)]['SubtypeStringID'] for i in range(things['common']['ThingsCount'])]
assert models.count('CHICKEN_GRW') == 3
assert models.count('CHICKEN_MAT') == len(flock)-3
slabs = np.fromfile(game/'levels/nexus_sandbox/map30000.slb','<u2').reshape(85,85)
assert np.all(slabs[cy-2:cy+3,cx-2:cx+3]==GARDEN)
for ext in ('knm','ktx2'):
    name='models/dk2_motherchick.'+ext
    assert (fx/name).read_bytes() == (BASE/'fxdata'/name).read_bytes()
chick = (fx/'models/dk2_motherchick.knm').read_bytes()
for clip in (b'Idle',b'Walk',b'Grab'):
    assert clip+b'\0' in chick
print('Hatchery verified. Nine meshes, two PBR sets, 25 slabs and twelve live food objects with Mother Chick animations.')
