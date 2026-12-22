"""Check the shipped vault and the isolated live-hoard demonstration."""
from pathlib import Path
import struct
import tomllib
import numpy as np
from stage import root, BASE, OUT, hoards

game = OUT/'treasury'
fx = game/'fxdata'
from tools.room_pbr_stage import check_pbr
check_pbr(fx,'portal')
check_pbr(fx,'treasury')
data = (fx/'nexus-treasury.dat').read_bytes()
assert (game/'.corridor-test').is_file()
assert data == (root/'art/treasury/mesh/nexus-treasury.dat').read_bytes()
assert data[:8] == b'KNTRES02' and len(data) <= 512*1024
assert (fx/'heart-pbr.ktx2').is_file() and (fx/'heart-v1.flag').is_file()
assert (fx/'treasury.dat').read_bytes() == (BASE/'fxdata/treasury.dat').read_bytes()
assert not (BASE/'fxdata/nexus-treasury.dat').exists()
offset = 8
for part,materials in enumerate([{5,8,9},{8,9,11},{6,8,9,12},{1,7},{6,8,9},{1,8,9},
                                 {2,8,10,11},{6,8,9},{2,8,10},{8,9,11,12}]):
    n,m,frames = struct.unpack_from('<HHH',data,offset)
    assert 0<n<=12288 and 0<m<=4096 and frames==0
    offset += 6
    vertices = np.frombuffer(data,dtype='<u2',count=n*5,offset=offset).reshape(-1,5)
    offset += 10*n
    tris = np.ndarray((m,3),dtype='<u2',buffer=data,offset=offset,strides=(7,2))
    offset += 7*m
    assert tris.max()<n
    slots = vertices[:,3]//16384 + 4*(vertices[:,4]//16384)
    if part==3:
        # Paving uses a complete, unbroken sheet, independent of the fittings atlas.
        assert np.all(vertices[:,3:].min(axis=0)==0) and np.all(vertices[:,3:].max(axis=0)==65535)
    else:
        assert materials <= set(slots.tolist()),part
        assert np.all(slots[tris]==slots[tris[:,:1]])
    xyz = vertices[:,:3].view('<i2').astype(np.int32)
    a,b,c = xyz[tris].transpose(1,0,2)
    assert np.all(np.any(np.cross(b-a,c-a),axis=1)),part
assert offset == len(data)
with (game/'levels/nexus_sandbox/map30000.tngfx').open('rb') as f:
    things = tomllib.load(f)
models = [things['thing'+str(i)]['SubtypeStringID'] for i in range(things['common']['ThingsCount'])]
assert sorted(name for name in models if name.startswith('GOLD_HOARD_')) == [f'GOLD_HOARD_{i}' for i in range(1,6)]
assert models.count('STEEL') == 2 and len(hoards)==5
print('Treasury verified. Ten static meshes, five native hoards, two doors and unchanged stock treasury.')
