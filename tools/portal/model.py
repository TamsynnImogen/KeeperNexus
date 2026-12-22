"""Build the Nexus portal in Blender units of one subtile."""
import bpy
from math import pi, sin, cos
from mathutils import Vector, Matrix
from pathlib import Path
import random
import runpy

root=Path(__file__).resolve().parents[2]
out=root/'art/portal'
(out/'mesh').mkdir(parents=True,exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene=bpy.context.scene
scene.render.engine='CYCLES'
scene.cycles.samples=10
scene.cycles.max_bounces=3
scene.world=bpy.data.worlds.new('Vault')
scene.world.color=(.12,.14,.19)
rng=random.Random(2019)
materials=runpy.run_path(str(root/'tools/portal/materials.py'))
atlas=materials['studio_material']('portal')
mats=[atlas]
# Turquoise indicates the owner-coloured slots in the studio.
for i,energy in [(10,.24),(14,1.1),(15,.69)]:
    m=atlas.copy()
    m.name={10:'Cut jewel',14:'Leyline',15:'Shard'}[i]
    shader=m.node_tree.nodes.get('Principled BSDF')
    shader.inputs['Emission Color'].default_value=(.004,.84,1,1)
    shader.inputs['Emission Strength'].default_value=energy
    mats.append(m)

def start():
    global verts,faces,slots
    verts=[];faces=[];slots=[]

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

def pole(first,n,point,m,top):
    # Terminate on a shared point. A narrow cap collapses when the engine
    # rounds poses to integer coordinates for a one-slab portal.
    tip=len(verts)
    verts.append(point)
    for i in range(n):
        a=first+i;b=first+(i+1)%n
        face((tip,a,b) if top else (tip,b,a),m)

def jewel(x,y,z,w,h,m=15):
    first=len(verts)
    verts.extend((x+w*cos(i*2*pi/5),y+w*sin(i*2*pi/5),z) for i in range(5))
    pole(first,5,(x,y,z-h),m,False)
    pole(first,5,(x,y,z+h),m,True)

def finish(name):
    mesh=bpy.data.meshes.new(name)
    mesh.from_pydata(verts,[],faces);mesh.update()
    for mat in mats:mesh.materials.append(mat)
    uv=mesh.uv_layers.new(name='Portal atlas')
    for poly,m in zip(mesh.polygons,slots):
        poly.material_index={10:1,14:2,15:3}.get(m,0)
        axis=max(range(3),key=lambda i:abs(poly.normal[i]))
        a,b=[i for i in range(3) if i!=axis]
        if name=='Orrery':a,b=0,2
        for li,vi in zip(poly.loop_indices,poly.vertices):
            p=verts[vi]
            if m==10:
                # Light direction and crown angle are constant per facet.
                u=.5+.43*poly.normal.dot(Vector((-.53,-.51,.68)).normalized())
                v=.5+.43*poly.normal.z
            elif name=='Threshold':
                u=.5+p[0]/10;v=.5+p[1]/10
            elif name=='Archivolt':
                u=.5+.28*p[0];v=.08+.21*p[2]
            else:
                u=.5+.41*sin(1.73*p[a]+.53*p[b])
                v=.5+.41*sin(1.48*p[b]-.35*p[a]+.7)
            uv.data[li].uv=((m%4+u)/4,(3-m//4+v)/4)
    ob=bpy.data.objects.new(name,mesh)
    scene.collection.objects.link(ob)
    return ob

start()
block(0,0,-.09,9,9,.10,7,0)
for y in range(9):
    edges=[-4.5]+([i-3.5 for i in range(0,8,2)] if y%2 else [i-2.5 for i in range(0,8,2)])+[4.5]
    for l,r in zip(edges,edges[1:]):
        block((l+r)*.5,y-4,.006,r-l-.024,.976,rng.uniform(.076,.098),rng.choice([0,1,2,2,3]),.043)
# Rounded square boundary and bronze keystones.
for k in range(4):
    start_idx=len(verts)
    arc=[(2.42+1.45*cos(j*pi/16),2.42+1.45*sin(j*pi/16),.102) for j in range(9)]
    route=[(3.87,.25,.102)]+arc+[(.25,3.87,.102)]
    tube(route,.127,6,6)
    tube([(x,y,.198) for x,y,z in route],.056,14,5)
    block(0,3.87,.085,.656,.606,.148,2)
    for sign in [-1,1]:
        j=len(verts)
        loft([[(sign*x,sign*y,z) for x,y in [(.024,-.073),(.241,-.158),(.241,.158),(.024,.073)]] for z in [.229,.264]],9)
        turn(j,0,0,3.87)
    turn(start_idx,k*pi/2)
# A single square keystone. Its four channels end against bronze butterfly keys.
block(0,0,.087,4.01,4.01,.144,0,.063)
block(0,0,.225,3.86,3.86,.116,2,.045)
for k in range(4):
    j=len(verts)
    block(1.645,1.645,.325,.57,.57,.14,3,.063)
    for s in [-1,1]:
        loft([[(1.645+s*x,1.645+s*y,z) for x,y in [(.012,-.19),(.134,0),(.012,.19)]] for z in [.462,.501]],9)
        loft([[(s*x,1.735+s*y,z) for x,y in [(.01,-.06),(.184,-.133),(.184,.133),(.01,.06)]] for z in [.416,.476]],9)
    block(0,1.735,.323,.46,.39,.11,0,.021)
    path=[(.28,1.725,.35)]+[(.664+1.061*cos(a*pi/16),.664+1.061*sin(a*pi/16),.35) for a in range(8,-1,-1)]+[(1.725,.28,.35)]
    tube(path,.088,6,5)
    tube([(x,y,z+.065) for x,y,z in path],.05,14,5)
    turn(j,k*pi/2)

# An annular stone lip surrounds the spiral carved into the central disc.
lathe(0,0,[(.312,1.544),(.411,1.529),(.467,1.476)],0,36)
lathe(0,0,[(.464,1.417),(.506,1.38)],12,40)
for k in range(16):
    a=k*pi/8
    def rim(inner,outer,z):
        return [(r*cos(a+t),r*sin(a+t),z) for r,t in [(inner,-.19),(outer,-.19),(outer,.19),(inner,.19)]]
    loft([rim(1.371,1.53,.417),rim(1.37,1.51,.539),rim(1.389,1.476,.567)],rng.choice([0,1,3]),edge=4)
floor=finish('Threshold')

# Paired swept stone horns framing the rift. Each rib follows the same curve.
start()
for sign in (1,-1):
    j=len(verts)
    block(2.23,0,.095,1.28,1.62,.47,2,.091)
    block(2.23,0,.49,1.07,1.41,.365,0,.069)
    block(2.23,0,.72,1.116,1.48,.119,8)
    spine=[(.66,2.21,.56,.632),(1.10,2.13,.484,.576),(1.75,2.08,.41,.491),
           (2.41,2.23,.38,.438),(3.04,2.42,.364,.425),(3.54,2.32,.33,.395),
           (4.01,2.053,.277,.355),(4.39,1.59,.196,.293),(4.67,1.021,.111,.182),(4.74,.66,.018,.035)]
    def section(z,x,w,d):
        return [(x+w*u,d*v,z) for u,v in [(-1,-.65),(-.76,-1),(.76,-1),(1,-.65),(1,.65),(.76,1),(-.76,1),(-1,.65)]]
    loft([section(*p) for p in spine],2)
    for side in [-1,1]:
        for dx,m,r in [(-.676,6,.084),(-.62,14,.034),(.64,3,.088)]:
            tube([(x+w*dx,side*(d+(.07 if m==14 else 0)),z) for z,x,w,d in spine[:-1]],r,m)
        for z,x,w,d in [spine[1],spine[4]]:
            block(x,side*(d+.021),z-.067,.578,.122,.14,8,.022)
        jewel(2.187,side*.517,2.19,.158,.355,9)
        jewel(2.187,side*.578,2.19,.103,.236)
    turn(j,0 if sign==1 else pi)
frame=finish('Crescent gate')

start()
# The game emits smoke between the counter-rotating rings.
orbits=[]
for i in range(2):
    j=len(verts)
    radius=1.37+.192*i
    tilt=Matrix.Rotation(.42 if i==0 else -.68,3,'X')
    nodes=[tilt@Vector((radius*cos(k*pi/20),0,radius*sin(k*pi/20)))+Vector((0,0,2.72)) for k in range(40)]
    tube(nodes,.094,8,8,True)
    for k in [0,10,20,30]:
        x,y,z=nodes[k]
        jewel(x,y,z,.16,.239,9)
        jewel(x,y-.098,z,.091,.157)
        jewel(x,y+.098,z,.091,.157)
    orbits.append((j,len(verts)))
eye=finish('Orrery')
eye.shape_key_add(name='Rest')
for j in range(1,16):
    t=2*pi*j/16
    pose=eye.shape_key_add(name='Orbit %02d'%j)
    for i,(first,end) in enumerate(orbits):
        rotation=Matrix.Rotation(t if i==0 else -t,3,'Z')
        for vi in range(first,end):pose.data[vi].co=rotation@Vector(verts[vi])
    for d in [-1,0,1]:
        pose.value=int(d==0)
        pose.keyframe_insert(data_path='value',frame=1+5*(j+d))
scene.frame_start=1;scene.frame_end=81;scene.frame_set(1)

# Each crystal is cut with a crown, a broad girdle and a darker underside.
def crystal(x,y,z,w,h,tilt,angle,facets=6):
    transform=Matrix.Rotation(angle,3,'Z')@Matrix.Rotation(tilt,3,'Y')
    def tip(x0,y0,z0):
        return tuple(Vector((x,y,z))+transform@Vector((x0,y0,z0)))
    idx=len(verts)
    for height,r,shift in [(-.17,.94,0),(.31,1,.15),(.77,.55,.46)]:
        for k in range(facets):
            a=(k+shift)*2*pi/facets
            verts.append(tip(w*r*cos(a),w*r*sin(a),height*h))
    for row in range(2):
        first=idx+row*facets
        for k in range(facets):
            a=first+k;b=first+(k+1)%facets
            face((a,b,b+facets),10)
            face((a,b+facets,a+facets),10)
    pole(idx,facets,tip(0,0,-h*.79),10,False)
    pole(idx+facets*2,facets,tip(0,0,h),10,True)

def vessel(profile,n):
    # Interleave antique and polished metal along a hollow turned section.
    for row,(r,z,m) in enumerate(profile):
        first=len(verts)
        for k in range(n):
            a=2*pi*k/n
            verts.append((r*cos(a),r*sin(a),z))
        if row:
            for k in range(n):
                a=first+k;b=first+(k+1)%n
                face((a-n,b-n,b,a),m)
    face(range(first,first+n),6)

start()
for k in range(4):
    j=len(verts)
    if k%2==0:
        lathe(0,0,[(.077,.555),(.211,.563),(.288,.446)],2,8)
        lathe(0,0,[(.262,.458),(.36,.431),(.752,.313),(.811,.288)],3,8)
        lathe(0,0,[(.75,.339),(.84,.362),(.92,.269)],8)
        lathe(0,0,[(.898,.214),(1.074,.147),(1.234,.229)],11)
        for z,w in [(.345,.453),(1.158,.223)]:
            lathe(0,0,[(z,w),(z+.072,w)],9,8)
        for s in [-1,1]:
            pts=[(0,0,1.24),(s*.256,0,1.294),(s*.423,0,1.558),(s*.38,0,2.417),(s*.417,0,2.58)]
            tube(pts,.102,8)
            tube([(x,-.074,z) for x,y,z in pts],.047,11,5)
            jewel(s*.417,0,2.59,.124,.179,9)
            jewel(0,s*.398,.537,.116,.194,9)
        for z,w,h in [(1.568,.073,.137),(1.921,.202,.324),(2.315,.073,.15)]:
            crystal(0,0,z,w,h,0,.5)
    else:
        lathe(0,0,[(.083,.59),(.177,.609),(.227,.54)],2,10)
        vessel([(.305,.19,0),(.38,.338,8),(.599,.484,11),(.707,.661,8),
                (.743,.746,11),(.761,.798,9),(.751,.873,8),(.679,.904,9),
                (.622,.861,8),(.549,.629,11),(.384,.547,6)],16)
        for q in range(4):
            a=len(verts)
            block(0,-.431,.153,.225,.31,.19,8,.027)
            tube([(0,-.417,.245),(0,-.56,.46),(0,-.72,.678)],.075,8,5)
            jewel(0,-.743,.695,.135,.219,9)
            jewel(0,-.813,.695,.081,.139,6)
            turn(a,q*pi/2)
        for i in range(9):
            a=2*pi*i/9
            crystal(.452*cos(a),.452*sin(a),rng.uniform(.818,.927),
                    rng.uniform(.134,.174),rng.uniform(.135,.233),rng.uniform(.1,.85),a+.5,5)
        for i in range(4):
            a=i*pi/2+.2
            crystal(.253*cos(a),.253*sin(a),.937,.151,.229,.52,a,5)
        crystal(0,0,1.113,.232,.41,.35,k+.4)
    a=k*pi/2+pi/4
    turn(j,a-pi/2,4.44*cos(a),4.44*sin(a))
fixtures=finish('Reliquaries')

start()
for y in range(5):
    for x in [-1,0,1]:
        block(x,.047,.795*y,.991,.28,.783,2 if (x+y)%2 else 3,.041)
for s in [-1,1]:
    x=s*1.282
    block(x,-.165,0,.431,.496,3.99,2,.062)
    for z in [.012,3.39]:block(x,-.164,z,.478,.545,.568,3,.066)
    for u in [-.117,0,.117]:block(x+u,-.413,.536,.077,.077,2.858,0,0)
    jewel(x,-.468,3.622,.144,.237,9)
for r,m in [(1.05,3),(.88,0),(.762,14)]:
    tube([(r*cos(k*pi/16),-.211,1.25+1.83*r*sin(k*pi/16)) for k in range(17)],.035 if m==14 else .102,m)
for z,r in [(.653,.074),(1.259,.154),(1.862,.078)]:crystal(0,-.219,z,r,r*1.84,0,0)
wall=finish('Archivolt')
runpy.run_path(str(root/'tools/portal/export.py'))
# Studio stand-in for the two channels the game shades on the disc.
start()
for offset in (0,pi):
    path=[]
    for i in range(80):
        r=.016*i
        angle=offset-4.15*r
        path.append((r*cos(angle),r*sin(angle),.51))
    tube(path,.05,14)
finish('Spiral studio inlay')
for k in range(3):
    ob=wall if not k else wall.copy()
    if k: scene.collection.objects.link(ob)
    ob.location=(3*(k-1),4.45,0)
for x,y,z,p,c in [(-4,-5,8,1100,(1,.74,.53)),(4,4,6,770,(.52,.72,1)),(0,-1.3,2.61,137,(.22,.9,1))]:
    data=bpy.data.lights.new('Glow','POINT' if x==0 else 'AREA')
    data.energy=p;data.color=c
    ob=bpy.data.objects.new('Glow',data);scene.collection.objects.link(ob)
    ob.location=(x,y,z)
    if x:
        data.size=5
        ob.rotation_euler=(Vector((0,0,1.75))-ob.location).to_track_quat('-Z','Y').to_euler()
cam=bpy.data.objects.new('Camera',bpy.data.cameras.new('Ortho'))
scene.collection.objects.link(cam);scene.camera=cam;cam.data.type='ORTHO'
cam.location=(5,-14,10)
cam.rotation_euler=(Vector((0,0,1.7))-cam.location).to_track_quat('-Z','Y').to_euler()
cam.data.ortho_scale=14
scene.render.resolution_percentage=100
scene.render.resolution_x=1440;scene.render.resolution_y=1080
scene.render.filepath='//studio.png'
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Portal.blend'))
bpy.ops.render.render(write_still=True)
