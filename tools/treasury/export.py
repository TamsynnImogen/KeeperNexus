"""Pack the static vault, hoard and wall components."""
import bpy
import struct
from pathlib import Path

out=Path(__file__).resolve().parents[2]/'art/treasury/mesh'
data=bytearray(b'KNTRES02')
def coords(v):
    return round(v.x*256),round(-v.y*256),round(v.z*256)

for name in ('Drawstring purse','Stamped ingots','Open coffer','Vault pavement','Brass boundary',
             'Riveted plinth','Strapped masonry','Combination lock','Vault pier','Assay scales'):
    mesh=bpy.context.scene.objects[name].data
    mesh.calc_loop_triangles()
    corners={}
    triangles=[]
    for tri in mesh.loop_triangles:
        ids=[]
        for vi,li in zip(tri.vertices,tri.loops):
            u,v=mesh.uv_layers.active.data[li].uv
            key=(vi,round(65535*u),round(65535*(1-v)))
            ids.append(corners.setdefault(key,len(corners)))
        light=.7+.295*tri.normal.dot((-.41,-.52,.738))
        triangles.append(struct.pack('<HHHB',*ids,round(light*255)))
    print(name,len(corners),len(triangles),0,flush=True)
    assert 0<len(triangles)<=4096 and len(corners)<=12288
    data.extend(struct.pack('<HHH',len(corners),len(triangles),0))
    for vi,u,v in corners:data.extend(struct.pack('<hhhHH',*coords(mesh.vertices[vi].co),u,v))
    data.extend(b''.join(triangles))
print('Treasury bytes',len(data),flush=True)
assert len(data)<=512*1024
(out/'nexus-treasury.dat').write_bytes(data)
