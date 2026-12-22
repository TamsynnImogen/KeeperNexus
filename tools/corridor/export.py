"""Run in Blender with the editable source loaded. Only output original mesh parts."""
import bpy, sys, struct
from pathlib import Path
from mathutils import Vector

root=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(root/'tools'))
from export_wall_meshes import export_wall_panel, model_part

out=root/'art/corridor/mesh'
out.mkdir(exist_ok=True)
objects=bpy.context.scene.objects
def point(obj,vertex):
    x,y,z=vertex.co
    return round(256*x),round(-256*y),round(256*z)

pier=objects['Pier']
pier.data.calc_loop_triangles()
(out/'pier.bin').write_bytes(model_part(pier,pier.data.loop_triangles,point))

# Keep one atlas location per vertex/material for the emissive lantern.
lamp=objects['Lantern'].data
lamp.calc_loop_triangles()
verts={}
faces=[]
for tri in lamp.loop_triangles:
    mat=tri.material_index
    idx=[]
    for j in tri.vertices:
        p=lamp.vertices[j].co
        u=(mat%4+.5+p.x)/4
        v=(mat//4+.15-.7*p.z)/4
        q=(*point(None,lamp.vertices[j]),round(u*65535),round(v*65535))
        assert abs(q[0])<=256 and 0<=q[1]<=256 and -256<=q[2]<=0, q
        idx.append(verts.setdefault(q,len(verts)))
    shade=round(255*(.78+.22*max(0,tri.normal.dot(Vector((-.32,-.42,.84))))))
    faces.append(struct.pack('<HHHB',*idx,shade))
assert len(verts)<=480 and len(faces)<=512, (len(verts),len(faces))
(out/'lantern.dat').write_bytes(b'KNWTRCH1'+struct.pack('<HHH',len(verts),len(faces),140)
    +b''.join(struct.pack('<hhhHH',*p) for p in verts)+b''.join(faces))

# The renderer decides which revealed thresholds need a sign.
sign=objects['Wayfinder']
sign.data.calc_loop_triangles()
(out/'wayfinder.dat').write_bytes(b'KNCFLAG1'+model_part(sign,sign.data.loop_triangles,point))
for i in range(6):
    objects['Wall '+str(i)].location=(0,0,0)
bpy.context.view_layer.update()
tmp=root/'out/corridor/export.blend'
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(tmp),copy=True)
parts=b''.join(export_wall_panel(tmp,'Wall '+str(i),None) for i in range(6))
(out/'walls.bin').write_bytes(parts)
print('Corridor panel bytes',len(parts))
