"""Validate static 4x4 room atlas meshes in renderer part order."""
import struct
import numpy as np

def check_parts(data, required_slots):
    offset = 8
    for part,materials in enumerate(required_slots):
        n,m,frames = struct.unpack_from('<HHH',data,offset)
        assert 0<n<=12288 and 0<m<=4096 and frames==0
        offset += 6
        vertices = np.frombuffer(data,dtype='<u2',count=n*5,offset=offset).reshape(-1,5)
        offset += 10*n
        tris = np.ndarray((m,3),dtype='<u2',buffer=data,offset=offset,strides=(7,2))
        offset += 7*m
        assert tris.max()<n
        slots = vertices[:,3]//16384 + 4*(vertices[:,4]//16384)
        assert materials <= set(slots.tolist()),part
        assert np.all(slots[tris]==slots[tris[:,:1]])
        xyz = vertices[:,:3].view('<i2').astype(np.int32)
        a,b,c = xyz[tris].transpose(1,0,2)
        assert np.all(np.any(np.cross(b-a,c-a),axis=1)),part
    assert offset == len(data)
