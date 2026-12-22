"""Check the staged portal, including interpolation in both room sizes."""
from pathlib import Path
import struct
import sys
import numpy as np

root = Path(__file__).resolve().parents[2]
sys.path.insert(0,str(root))
fx = root/'out/corridor/portal/fxdata'
from tools.room_pbr_stage import check_pbr
check_pbr(fx,'portal')
data = (fx/'nexus-portal.dat').read_bytes()
assert data == (root/'art/portal/mesh/nexus-portal.dat').read_bytes()
assert data[:8] == b'KNPORT01' and len(data) <= 512*1024
assert (fx/'heart-v1.flag').exists() and (fx/'heart-pbr.ktx2').exists()
stock = root/'out/stock-run/fxdata'
assert (fx/'underworld-gateway.dat').read_bytes() == (stock/'underworld-gateway.dat').read_bytes()
assert not (stock/'nexus-portal.dat').exists()

def check_motion(poses, triangles):
    def normals(points):
        a,b,c = points[triangles].transpose(1,0,2)
        return np.cross(b-a,c-a)

    assert np.array_equal(poses[0],poses[-1])
    assert not np.array_equal(poses[0],poses[4])
    for i,(start,end) in enumerate(zip(poses,poses[1:])):
        # Compare against the start of this interval, since the rings rotate
        # by a full turn. Match signed lroundf, then integer division in C.
        reference = normals(start)
        for step in range(16):
            delta = (end-start)*step/16
            points = start + np.sign(delta)*np.floor(np.abs(delta)+.5)
            for divisor in (1,3):
                normal = normals(np.trunc(points/divisor))
                assert np.all((normal*reference).sum(axis=1)>0), ('Collapsed or inverted face',i,step,divisor)

offset = 8
for part,frames in enumerate([0,0,17,0,0]):
    count,faces,keys = struct.unpack_from('<HHH',data,offset)
    assert 0<count<=12288 and 0<faces<=4096 and keys==frames
    offset += 6
    verts = np.frombuffer(data,dtype='<u2',count=count*5,offset=offset).reshape(-1,5)
    offset += 10*count
    triangles = np.ndarray((faces,3),dtype='<u2',buffer=data,offset=offset,strides=(7,2))
    assert triangles.max()<count
    offset += faces*7
    slots = verts[:,3]//16384 + 4*(verts[:,4]//16384)
    assert np.all(slots[triangles] == slots[triangles[:,:1]])
    assert 13 not in slots, 'Smoke must have no opaque core'
    for material in [{12,14},{14},{8,15},{10,11},{10,14}][part]:
        assert material in slots
    if keys:
        poses = np.frombuffer(data,dtype='<i2',count=keys*count*3,offset=offset).reshape(keys,count,3)
        check_motion(poses.astype(np.float32), triangles)
        offset += keys*count*6
assert offset == len(data)
print('Portal verified. Five mesh parts, 256 motion samples per size and unchanged installed gateway.')
