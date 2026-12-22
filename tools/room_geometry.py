"""Blender primitives for room kits with 4 by 4 material atlases."""
import bpy
from math import pi, sin, cos
from mathutils import Vector, Matrix

verts=[];faces=[];slots=[]

def start():
    verts.clear();faces.clear();slots.clear()

def face(indices,m):
    faces.append(tuple(indices));slots.append(m)

def loft(rings,m,cap=True,edge=None):
    n=len(rings[0]);base=len(verts)
    if cap:face(range(base+n-1,base-1,-1),m)
    for j,ring in enumerate(rings):
        verts.extend(ring)
        if not j:continue
        for i in range(n):
            a=base+i;b=base+(i+1)%n
            face((a,b,b+n,a+n),edge if edge!=None and j==len(rings)-1 else m)
        base+=n
    if cap:face(range(base,base+n),m)

def block(x,y,z,w,d,h,m,c=.034):
    def ring(lift,trim):
        u=w/2-trim;v=d/2-trim
        return [(x+a,y+b,z+lift) for a,b in [(-u,-v),(u,-v),(u,v),(-u,v)]]
    loft([ring(0,0),ring(h-c,0),ring(h,c)] if c else [ring(0,0),ring(h,0)],m)

def turn(begin,a,x=0,y=0):
    for j in range(begin,len(verts)):
        u,v,z=verts[j]
        verts[j]=(x+u*cos(a)-v*sin(a),y+v*cos(a)+u*sin(a),z)

def lathe(x,y,profile,m,n=10):
    loft([[(x+r*cos(2*pi*(k+.5)/n),y+r*sin(2*pi*(k+.5)/n),z) for k in range(n)] for z,r in profile],m)

def tube(nodes,r,m,n=6,closed=False):
    points=list(map(Vector,nodes))
    rings=[];axis=None
    for j,p in enumerate(points):
        a=points[(j+1)%len(points)] if closed else points[min(j+1,len(points)-1)]
        b=points[j-1] if closed else points[max(j-1,0)]
        t=(a-b).normalized()
        if axis is None:axis=t.orthogonal().normalized()
        axis=(axis-t*axis.dot(t)).normalized()
        normal=t.cross(axis)
        rings.append([tuple(p+r*(axis*cos(2*pi*k/n)+normal*sin(2*pi*k/n))) for k in range(n)])
    loft(rings+rings[:1] if closed else rings,m,not closed)

def finish(name, floor_material=None):
    mesh=bpy.data.meshes.new(name)
    mesh.from_pydata(verts,[],faces);mesh.update()
    floor_tile=floor_material is not None
    mesh.materials.append(floor_material if floor_tile else hardware)
    if 14 in slots:mesh.materials.append(glow)
    uv=mesh.uv_layers.new(name='Room atlas')
    for poly,m in zip(mesh.polygons,slots):
        if floor_tile:
            for li,vi in zip(poly.loop_indices,poly.vertices):
                x,y,z=verts[vi]
                uv.data[li].uv=(.5+x/3,.5+y/3)
            continue
        if m==14:poly.material_index=1
        axis=max(range(3),key=lambda i:abs(poly.normal[i]))
        a,b=[i for i in range(3) if i!=axis]
        # Dominant-axis planar UVs. Keep opposite corners separate even
        # across the longest slabs, with a little margin at swatch borders.
        centre=poly.center
        span=max(.77,max(abs(verts[v][k]-centre[k]) for v in poly.vertices for k in (a,b)))
        for li,vi in zip(poly.loop_indices,poly.vertices):
            p=verts[vi]
            u=.5+.395*(p[a]-centre[a])/span+.035*sin(centre[b]*6)
            v=.5+.395*(p[b]-centre[b])/span+.035*cos(centre[a]*7)
            if name in wall_names:u,v=.5+.28*p[0],.062+.216*p[2]
            uv.data[li].uv=((m%4+u)/4,(3-m//4+v)/4)
    ob=bpy.data.objects.new(name,mesh)
    scene.collection.objects.link(ob)
    return ob

def rotate(start,axis,a,origin=(0,0,0)):
    R=Matrix.Rotation(a,3,axis)
    for i in range(start,len(verts)):
        verts[i]=tuple(Vector(origin)+R@Vector(verts[i]))

# Circular reliefs and cut, split diamonds face the player along -Y.
def boss(x,y,z,r,m=9,d=.043,n=8):
    j=len(verts)
    lathe(0,0,[(0,r),(.59*d,r),(d,r*.73)],m,n)
    rotate(j,'X',pi/2,(x,y,z))

def emblem(x,y,z,r,m=9):
    for s in (-1,1):
        j=len(verts)
        shape=[(.038,-1),(.61,0),(.038,1),(.038,.36),(.23,0),(.038,-.36)]
        if s<0:shape.reverse()
        loft([[(s*a*r,b*r,t) for a,b in shape] for t in (0,.024)],m)
        rotate(j,'X',pi/2,(x,y,z))
