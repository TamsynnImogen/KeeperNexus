"""Export static kit, cyclic shape keys and the walkable 49x49 surface."""
from pathlib import Path
import struct
import bpy
from mathutils.bvhtree import BVHTree

out=Path(__file__).resolve().parents[2]/'art/heart/mesh'
objs=bpy.context.scene.objects
floor,steps,core,bowl,wall=[objs[name] for name in ('Heart pavement','Steps and talons','The beating heart','Cinder bowl','Arterial wall')]

def point(co):
    x,y,z=co
    return round(x*256),round(-y*256),round(z*256)

def part(ob):
    mesh=ob.data
    mesh.calc_loop_triangles()
    keys=mesh.shape_keys
    corners={}
    triangles=[]
    for tri in mesh.loop_triangles:
        if ob == floor and tri.normal.z < -.99:continue
        if ob == floor and abs(tri.normal.z)<.001 and max(mesh.vertices[i].co.z for i in tri.vertices)<.066:continue
        ids=[]
        for vi,li in zip(tri.vertices,tri.loops):
            u,v=mesh.uv_layers.active.data[li].uv
            idx=(vi,round(u*65535),round((1-v)*65535))
            ids.append(corners.setdefault(idx,len(corners)))
        light=tri.normal.dot((-.41,-.52,.738))
        shade=(.61+.39*light if keys else .704+.294*light)
        if keys and tri.material_index==13:shade=.86  # Smooth lighting is in the UVs.
        triangles.append(struct.pack('<HHHB',*ids,round(255*shade)))
    frames=13 if keys else 0
    print(ob.name,len(corners),len(triangles),frames,flush=True)
    assert len(corners)<=12288 and len(triangles)<=4096
    data=bytearray(struct.pack('<HHH',len(corners),len(triangles),frames))
    for i,u,v in corners:
        data.extend(struct.pack('<hhhHH',*point(mesh.vertices[i].co),u,v))
    data.extend(b''.join(triangles))
    for j in range(frames):
        pose=keys.key_blocks[j%(frames-1)]
        for i,_,_ in corners:
            data.extend(struct.pack('<hhh',*point(pose.data[i].co)))
    return data

model=b'KNWHART2'+part(floor)+part(steps)+part(core)
model=bytearray(model)
points=[];tris=[]
def append_surface(ob,shift):
    offset=len(points)
    points.extend(v.co+shift for v in ob.data.vertices)
    tris.extend(tuple(i+offset for i in tri.vertices) for tri in ob.data.loop_triangles
                if ob != bowl or tri.material_index != 15)  # Fire has no collision.
from mathutils import Vector
for ob in (floor,steps):
    append_surface(ob,Vector((0,0,0)))
# Include the four solid plinths in the navigation samples, but not the
# floating heart, which would lift creatures into the air.
bowl.data.calc_loop_triangles()
for x in (-878,878):
    for y in (-878,878):
        append_surface(bowl,Vector((x/256,y/256,.082)))
surface=BVHTree.FromPolygons(points,tris,all_triangles=True)
for y in range(49):
    for x in range(49):
        hit=surface.ray_cast((-4.5+x*9/48,4.5-y*9/48,7),(0,0,-1))[0]
        model.extend(struct.pack('<h',round(max(0,hit.z)*256) if hit else 0))
print('Heart bytes',len(model),flush=True)
assert len(model)<=512*1024
(out/'dungeon-heart.dat').write_bytes(model)
(out/'heart-fittings.dat').write_bytes(b'KNHRFIT1'+part(bowl)+part(wall))
