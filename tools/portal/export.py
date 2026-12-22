"""Pack the five original portal components and cyclic orbit samples."""
import bpy
import struct
from pathlib import Path

out=Path(__file__).resolve().parents[2]/'art/portal/mesh'
data=bytearray(b'KNPORT01')
def coords(v):
    return round(v.x*256),round(-v.y*256),round(v.z*256)

for name in ('Threshold','Crescent gate','Orrery','Reliquaries','Archivolt'):
    mesh=bpy.context.scene.objects[name].data
    mesh.calc_loop_triangles()
    keys=mesh.shape_keys
    count=len(keys.key_blocks)+1 if keys else 0
    corners={}
    triangles=[]
    for tri in mesh.loop_triangles:
        if name=='Threshold' and tri.normal.z<-.99:continue
        ids=[]
        for vi,li in zip(tri.vertices,tri.loops):
            u,v=mesh.uv_layers.active.data[li].uv
            key=(vi,round(65535*u),round(65535*(1-v)))
            ids.append(corners.setdefault(key,len(corners)))
        light=.7+.295*tri.normal.dot((-.41,-.52,.738))
        triangles.append(struct.pack('<HHHB',*ids,round(light*255)))
    print(name,len(corners),len(triangles),count,flush=True)
    assert 0<len(triangles)<=4096 and len(corners)<=12288 and count<=25
    data.extend(struct.pack('<HHH',len(corners),len(triangles),count))
    for vi,u,v in corners:data.extend(struct.pack('<hhhHH',*coords(mesh.vertices[vi].co),u,v))
    data.extend(b''.join(triangles))
    for j in range(count):
        key=keys.key_blocks[j%(count-1)]
        for vi,_,_ in corners:data.extend(struct.pack('<hhh',*coords(key.data[vi].co)))
print('Portal bytes',len(data),flush=True)
assert len(data)<=512*1024
(out/'nexus-portal.dat').write_bytes(data)
