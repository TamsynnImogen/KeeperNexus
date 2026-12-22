"""Build the Keeper Nexus Heart from original geometry. One unit = one subtile."""
from pathlib import Path
import bpy, sys, random, math
from math import pi, sin, cos, atan2, exp
from mathutils import Vector
from mathutils.bvhtree import BVHTree

root = Path(__file__).resolve().parents[2]
out = root/'art/heart'
work = root/'out/corridor/heart'
for path in [work,out/'mesh',out/'pbr',out/'textures']:
    path.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(root/'tools/corridor'))
from materials import bake

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine='CYCLES'
scene.cycles.samples=10
scene.cycles.max_bounces=3
scene.view_settings.view_transform='Standard'
scene.render.resolution_percentage=100
scene.render.resolution_x=scene.render.resolution_y=512
scene.world=bpy.data.worlds.new('Vault')
scene.world.color=(.1,.11,.15)
scene.render.image_settings.color_mode='RGB'
rng=random.Random(5617)
names=['Flint','Slate','Blue basalt','Grey basalt','Worn arris','Wine','Black iron','Grout',
       'Antique gold','Polished gold','Copper','Bronzed iron','Madder','Wine','Emissive glass','Ivory']
with bpy.data.libraries.load(str(root/'art/corridor/Corridor.blend')) as (_,data):
    data.materials=list(dict.fromkeys(names))
mats=[bpy.data.materials[n] for n in names]
# 10 is the team enamel. The upper row contains three ruby cuts and hot amber.
for i,name,color,power in [(5,'Garnet','450923',.04),(10,'Heraldry','d1b283',.03),
        (12,'Ruby shade','8b0924',.14),(13,'Ruby','c60926',.32),
        (14,'Ruby light','f62636',.92),(15,'Molten centre','ff9923',3.4)]:
    m=mats[i]=mats[8].copy()
    m.name=name
    linear=tuple((int(color[k:k+2],16)/255)**2.2 for k in (0,2,4))
    tree=m.node_tree
    shader=tree.nodes.get('Principled BSDF')
    shader.inputs['Metallic'].default_value=.53 if i==10 else .18
    shader.inputs['Roughness'].default_value=.26
    shader.inputs['Emission Color'].default_value=linear+(1,)
    shader.inputs['Emission Strength'].default_value=power
    for el,scale in zip(shader.inputs[0].links[0].from_node.color_ramp.elements,[.38,1.22]):
        el.color=tuple(v*scale for v in linear)+(1,)
    tree.nodes.get('Noise Texture').inputs['Scale'].default_value=27
    m.diffuse_color=linear+(1,)

def start():
    global verts,faces,slots
    verts=[];faces=[];slots=[]

def face(ids,m):
    faces.append(tuple(ids));slots.append(m)

def loft(rings,m,cap=True,ends=None):
    n=len(rings[0]);idx=len(verts)
    for ring in rings: verts.extend(ring)
    if cap: face(range(idx+n-1,idx-1,-1),m)
    for j in range(len(rings)-1):
        for k in range(n):
            a=idx+n*j+k;b=idx+n*j+(k+1)%n
            face([a,b,b+n,a+n],m if ends is None or j!=len(rings)-2 else ends)
    if cap: face(range(len(verts)-n,len(verts)),m)

def finish(name,atlas=False):
    mesh=bpy.data.meshes.new(name)
    mesh.from_pydata(verts,[],faces);mesh.update()
    for mat in mats: mesh.materials.append(mat)
    uv=mesh.uv_layers.new(name='Foundry UV')
    key=Vector((-.56,-.59,.62)).normalized()
    sheen=Vector((-.43,-.24,.87)).normalized()
    for poly,i in zip(mesh.polygons,slots):
        ruby=name=='The beating heart' and i==13
        poly.use_smooth=ruby
        poly.material_index=i
        a,b=[j for j in range(3) if j!=max(range(3),key=lambda j:abs(poly.normal[j]))]
        axes=(a,b)
        lo=[min(verts[j][k] for j in poly.vertices) for k in axes]
        size=[max(.34,max(verts[j][k] for j in poly.vertices)-low) for low,k in zip(lo,axes)]
        for li,vi in zip(poly.loop_indices,poly.vertices):
            p=verts[vi]
            if atlas:
                u=p[0]+2-(i%4);v=p[1]+2-(3-i//4)
            elif ruby:
                # Interpolate smooth lighting in the two coordinates of the ruby swatch.
                n=mesh.vertices[vi].normal
                u=.5+.41*n.dot(key);v=.5+.41*n.dot(sheen)
            elif i < 5:
                u,v=[.078+.844*(p[k]-low)/length for k,low,length in zip(axes,lo,size)]
            else:
                if name=="The beating heart" and i in (8,9,7,11): a,b=0,2
                u=.5+.414*sin(1.62*p[a]+.6*p[b]+.63*i)
                v=.5+.414*sin(1.9*p[b]-.3*p[a]+.54*i)
            # Local coordinates keep the emission registered to the geometry
            # as the camera moves. Steps and wall share one texture layer.
            if name=='Heart pavement':
                u=.5+p[0]/10;v=.5+p[1]/10
            elif name=='Arterial wall':
                u=.25+p[0]*.15;v=.06+p[2]*.22
            elif name=='Cinder bowl' and i==15:
                u,v=fire_uv[vi]
            elif name in ('Steps and talons','Cinder bowl'):
                u=.5+u*.5
            uv.data[li].uv=((i%4+u)/4,(3-i//4+v)/4)
    ob=bpy.data.objects.new(name,mesh)
    scene.collection.objects.link(ob)
    return ob

def rotate(idx,angle,x=0,y=0):
    for j in range(idx,len(verts)):
        a,b,z=verts[j]
        verts[j]=(x+a*cos(angle)-b*sin(angle),y+a*sin(angle)+b*cos(angle),z)

def box(x,y,z,w,d,h,m,b=0):
    def layer(t,k):
        a=w/2-k;f=d/2-k
        return [(x+i,y+j,z+t) for i,j in [(-a,-f),(a,-f),(a,f),(-a,f)]]
    loft([layer(0,0),layer(h-b,0),layer(h,b)] if b else [layer(0,0),layer(h,0)],m)

def lathe(x,y,profile,m,n=10):
    loft([[(x+r*cos(2*pi*(j+.5)/n),y+r*sin(2*pi*(j+.5)/n),z) for j in range(n)] for z,r in profile],m)

def path(nodes,radii,m,n=7):
    # Transport a section around a curved spine, preserving winding at elbows.
    P=list(map(Vector,nodes))
    rings=[];axis=None
    for j,(p,r) in enumerate(zip(P,radii)):
        t=(P[min(j+1,len(P)-1)]-P[max(j-1,0)]).normalized()
        if axis is None: axis=t.orthogonal().normalized()
        axis=(axis-t*axis.dot(t)).normalized()
        v=t.cross(axis)
        rings.append([tuple(p+r*(axis*cos(2*pi*k/n)+v*sin(2*pi*k/n))) for k in range(n)])
    loft(rings,m)

def band(r,w,z,h,m,n=32):
    rings=[]
    for i in range(n+1):
        a=2*pi*i/n
        rings.append([(t*cos(a),t*sin(a),b) for t,b in [(r-w/2,z),(r-w/2,z+h),(r+w/2,z+h),(r+w/2,z)]])
    loft(rings,m,False)

def crest(x,y,z,r,vertical=False):
    for sign in [-1,1]:
        points=[(.09*r,-r),(.77*r,0),(.09*r,r)]
        if sign<0:points=[(-a,b) for a,b in reversed(points)]
        loft([[(x+a,y-h,z+b) if vertical else (x+a,y+b,z+h) for a,b in points] for h in (0,.041)],10)

def lamp(name,typ,loc,power,tint,size):
    data=bpy.data.lights.new(name,typ);data.energy=power;data.color=tint
    obj=bpy.data.objects.new(name,data);scene.collection.objects.link(obj);obj.location=loc
    if typ=='AREA':
        data.size=size;obj.rotation_euler=(Vector((0,0,1))-obj.location).to_track_quat('-Z','Y').to_euler()
    else:data.shadow_soft_size=size
    return obj

key=lamp('Forge','AREA',(-3,-4,7),580,(1,.79,.57),4)
rim=lamp('Moon','AREA',(4,2,6),370,(.58,.72,1),4)
cam=bpy.data.objects.new('Camera',bpy.data.cameras.new('Ortho'))
scene.collection.objects.link(cam);scene.camera=cam;cam.data.type='ORTHO'
cam.location=(0,0,9);cam.data.ortho_scale=4
start()
for i in range(16):box(i%4-1.5,1.5-i//4,-.1,1,1,.1,i)
swatch=finish('Atlas',True)
scene.render.filepath=str(work/'heart.png')
bpy.ops.render.render(write_still=True)
bake(scene,mats,'heart',out,work,emission={5:.035,10:.07,12:.13,13:.31,14:.74,15:1.0})
bpy.data.objects.remove(swatch,do_unlink=True)

# Dark octagonal pavers with slate keystones, four arterial feeds and junction seals.
start()
box(0,0,-.08,9,9,.083,7)
for y in range(-4,5):
    for x in range(-4,5):
        if x*x+y*y<2.6:continue
        a=.489;b=.292+rng.uniform(-.019,.019)
        points=[(-b,-a),(b,-a),(a,-b),(a,b),(b,a),(-b,a),(-a,b),(-a,-b)]
        h=rng.uniform(.058,.081)
        loft([[(x+u*t,y+v*t,z) for u,v in points] for t,z in [(1,0),(1,h-.036),(.89,h)]],rng.choice([0,0,1,2,3]),ends=4)
for x in range(-4,4):
    for y in range(-4,4):
        if (x+.5)**2+(y+.5)**2 < 3:continue
        loft([[(x+.5+r*cos(j*pi/2),y+.5+r*sin(j*pi/2),z) for j in range(4)]
              for z,r in [(.014,.205),(.062,.205),(.096,.163)]],4)
for k in range(4):
    idx=len(verts)
    # Finish the pattern wholly inside the room, including the four corners.
    for i in range(9):
        x=i-3.5
        rings=[]
        for z,r in [(.014,.205),(.062,.205),(.096,.163)]:
            end=(4.497,4.497) if i==8 else (x+r,4.497)
            rings.append([(x-r,4.497,z),(min(x,4.497),4.5-r,z),(*end,z)])
        loft(rings,4)
    # One quarter of the circuit, including its swept elbow. The end section
    # coincides with the start of the next quarter after rotation.
    def gutter(sections,width=1,tee=False):
        # Recess the blood between two rounded brass lips.
        profile=[(-.169,.067),(-.169,.137),(-.125,.161),(-.093,.129),
                 (.093,.129),(.125,.161),(.169,.137),(.169,.067)]
        begin=len(verts)
        for x,y,a in sections:
            for d,z in profile:
                verts.append((x+d*width*cos(a),y+d*width*sin(a),z))
        for j in range(1,len(sections)):
            first=begin+(j-1)*len(profile)
            for i,m in enumerate([8,9,8,13,8,9,8]):
                a=first+i;b=a+len(profile)
                if tee and j==1 and i<3:
                    # Leave an inlet in the inner lip at the radial feed.
                    cut=len(verts)
                    for x in (-.098,.098):
                        for v in [a,a+1]:
                            verts.append((x,*verts[v][1:]))
                    face((a,cut,cut+1,a+1),m)
                    face((cut+2,b,b+1,cut+3),m)
                else:
                    face((a,b,b+1,a+1),m)
    # Travel clockwise with the outward normal on the left.
    elbow=[(3.56+.58*cos(a),3.56+.58*sin(a),a) for a in [pi*j/8 for j in range(4,-1,-1)]]
    gutter([(-3.56,4.14,pi/2)]+elbow,tee=True)
    gutter([(0,4.047,0),(0,3.57,0)],1.05)
    gutter([(0,2.66,0),(0,2.15,0)],1.05)
    for x in (-3.39,-2.12,-.334,.334,2.12,3.39):
        box(x,4.14,.081,.126,.399,.115,8)
    for y in (2.47,3.772):
        box(0,y,.082,.407,.119,.126,9)
    for sign in (-1,1):
        gutter(sorted([(sign*.39,3.11,pi/2),(sign*.935,3.11,pi/2)]),.78)
        box(sign*.901,3.11,.082,.156,.378,.121,8)
    # Flush stone boss inset within a thin luminous ring and bronze bezel.
    rings=[(.569,.074),(.556,.149),(.504,.187),(.457,.183),(.401,.183),(.37,.214),(.32,.215)]
    n=14
    for row,(r,z) in enumerate(rings):
        first=len(verts)
        for j in range(n):
            a=j*2*pi/n
            verts.append((r*cos(a),3.11+r*sin(a),z))
        if row:
            for j in range(n):
                a=first+j;b=first+(j+1)%n
                face((a-n,b-n,b,a),[11,11,8,14,9,8][row-1])
    face(range(first,first+n),2)
    crest(0,3.11,.214,.248)
    rotate(idx,k*pi/2)
floor=finish('Heart pavement')

start()
# Three concentric, individually chamfered courses.
for i,(r,z) in enumerate([(2.34,.075),(2.055,.318),(1.75,.565)]):
    for k in range(20):
        a=pi*(k-.486)/10;b=pi*(k+.486)/10
        m=12 if k%5==0 else rng.choice([0,2,3])
        def wedge(radius,h):
            return [(d*cos(t),d*sin(t),h) for d,t in [(r-.61,a),(radius,a),(radius,b),(r-.61,b)]]
        loft([wedge(r,z),wedge(r-.026,z+.197),wedge(r-.079,z+.252)],m,ends=4 if m!=12 else 13)
        if k%5==0:
            for side in [-1,1]:
                idx=len(verts)
                box(r-.148,side*(r-.15)*.153,z+.02,.414,.068,.252,8,.017)
                rotate(idx,k*pi/10)
lathe(0,0,[(.1,1.27),(.788,1.27),(.85,1.14)],11,24)
band(1.25,.1,.808,.09,9,28)
lathe(0,0,[(.85,1.09),(.886,1.06)],5,24)
band(.94,.033,.88,.041,12,24)
lathe(0,0,[(.882,.771),(.905,.73)],5,16)
band(.61,.045,.907,.033,14,20)
lathe(0,0,[(.906,.44),(.967,.281)],12)
# Curved stone talons flanking the floating gem.
for k in range(4):
    idx=len(verts)
    def horn(z,r,w,d):
        return [(r+w*a,d*b,z) for a,b in [(-1,-.7),(-.7,-1),(.7,-1),(1,-.7),(1,.7),(.7,1),(-.7,1),(-1,.7)]]
    loft([horn(*p) for p in [(.52,1.56,.44,.355),(.95,1.63,.368,.32),(1.42,1.85,.32,.23),(1.75,1.82,.231,.168),(2.05,1.61,.12,.09),(2.128,1.478,.019,.02)]],2)
    loft([horn(.81,1.62,.395,.35),horn(.918,1.63,.39,.343)],8)
    path([(1.72,-.303,1.11),(1.72,-.366,1.11)],[.144,.124],9,8)
    path([(1.72,.303,1.11),(1.72,.366,1.11)],[.144,.124],9,8)
    path([(1.26,0,.93),(1.53,0,1.436),(1.574,0,1.743),(1.437,0,2.084)],[.047,.061,.04,.007],14,5)
    rotate(idx,pi/4+k*pi/2)
steps=finish('Steps and talons')

# A single smooth ruby shell. Keep the meridians aligned down to the tip
# so each pose has the same topology, including the cleft between the lobes.
start()
N=32
profile=[(1.32,.139,-.244),(1.44,.316,-.203),(1.61,.511,-.151),
         (1.805,.694,-.105),(2.01,.872,-.074),(2.218,1.022,-.04),
         (2.44,1.147,-.004),(2.663,1.228,.015),(2.87,1.25,.028),
         (3.06,1.217,.026),(3.23,1.135,.02),(3.38,1.012,.01),
         (3.514,.843,0),(3.606,.657,-.016),(3.667,.461,-.021),
         (3.70,.286,-.027),(3.715,.142,-.03)]
def surface(x,y,z):
    valley=.341*exp(-((x-.08)*3.25)**2)*max(0,(z-2.86)/.855)
    return (x,y+.079*(z-2.45),z-valley+.065*x)
def cap_ring(first,n,point,m,reverse=False):
    centre=len(verts)
    verts.append(tuple(point))
    for i in range(n):
        a,b=first+i,first+(i+1)%n
        face((centre,b,a) if reverse else (centre,a,b),m)
for row,(z,r,off) in enumerate(profile):
    for i in range(N):
        t=i*2*pi/N
        verts.append(surface(off+r*cos(t),r*.786*sin(t),z))
    if row:
        for i in range(N):
            a=(row-1)*N+i;b=(row-1)*N+(i+1)%N
            face((a,b,b+N,a+N),13)
cap_ring(len(verts)-N,N,surface(-.03,0,3.72),13)
cap_ring(0,N,surface(-.275,0,1.23),13,True)
shell=BVHTree.FromPolygons(verts,faces)

# Raised gold filigree. Project both edges and the ridge onto the ruby.
# Broad strips keep their section even after integer world quantisation.
def vein(nodes,width,tip,lift=0,taper=False):
    points=[]
    for (a,z),(b,h) in zip(nodes,nodes[1:]):
        for t in (0,.333,.667):
            points.append((a+(b-a)*t,z+(h-z)*t))
    points.append(nodes[-1])
    for i,(a,z) in enumerate(points):
        tangent=(Vector(points[min(i+1,len(points)-1)])-Vector(points[max(0,i-1)])).normalized()
        w=width+(tip-width)*i/(len(points)-1)
        if taper and i<4:
            w=.024+(w-.024)*i/4
        for side in (-1,0,1):
            t=a-side*w*tangent.y
            direction=Vector((cos(t),sin(t),0))
            origin=Vector((0,0,z+side*w*tangent.x))+direction*2.5
            hit,normal,_,_=shell.ray_cast(origin,-direction)
            assert hit is not None,(a,z)
            verts.append(tuple(hit+normal*(lift+(.012 if side else .012+.59*w))))
        if i:
            for k in [len(verts)-6,len(verts)-5]:
                face((k,k+3,k+4,k+1),9)
for j in range(3):
    t=-1.1+j*2*pi/3
    trunk=[(t+.12,3.342),(t-.14,3.14),(t-.18,2.95),(t-.33,2.722),
           (t-.28,2.42),(t-.43,2.174),(t-.49,1.98),(t-.74,1.702),(t-.78,1.53)]
    vein(trunk,.057,.024,taper=True)
    for node,d in [(1,-1),(2,1),(3,-1),(4,1)]:
        u,z=trunk[node]
        vein([(u,z),(u+.246*d,z-.125),(u+.464*d,z-.17),
              (u+.57*d,z-.32),(u+.829*d,z-.464)],.035,.024,.004)
        vein([(u+.464*d,z-.17),(u+.589*d,z-.081),(u+.748*d,z-.05)],.026,.023,.006)

def vessel(pts,r):
    # Form the cuff and the recessed bore in one continuous surface.
    p,elbow,end=map(Vector,pts)
    d=(end-elbow).normalized()
    a=d.orthogonal().normalized();b=d.cross(a)
    n=12
    rings=[(p,1.3,12),(elbow,1.06,12),(end-.166*d,1,12),
           (end-.134*d,1.16,8),(end-.063*d,1.17,8),(end-.044*d,1.23,9),
           (end,1.21,8),(end+.026*d,1.12,9),(end+.026*d,.804,8),
           (end-.035*d,.74,5),(end-.15*d,.633,7)]
    for i,(centre,s,m) in enumerate(rings):
        start_idx=len(verts)
        for k in range(n):
            angle=2*pi*k/n
            verts.append(tuple(centre+r*s*(a*cos(angle)+b*sin(angle))))
        if i:
            for k in range(n):
                u=start_idx+k;v=start_idx+(k+1)%n
                face((u-n,v-n,v,u),m)
    cap_ring(start_idx-n*(len(rings)-1),n,p,12,True)
    cap_ring(start_idx,n,centre,5)
vessel([(-.43,-.127,3.03),(-.535,-.11,3.49),(-.781,-.086,3.956)],.223)
vessel([(.182,.14,3.13),(.122,.28,3.715),(.234,.251,4.096)],.258)
vessel([(.34,.28,3.14),(.72,.44,3.535),(.858,.678,3.853)],.154)
vessel([(.608,-.127,3.22),(1.016,-.10,3.366),(1.421,-.14,3.251)],.198)
vessel([(-.687,.173,2.96),(-1.06,.32,3.179),(-1.256,.433,3.426)],.162)
verts=[(x,y,z+.245) for x,y,z in verts]
core=finish('The beating heart')
core.shape_key_add(name='Rest')
def shape(v,t):
    x,y,z=v
    # A fast contraction, smaller second impulse, then a slower refill.
    def kick(phase):
        return exp(-((phase-.21)/.094)**2)+.54*exp(-((phase-.445)/.099)**2)
    f=kick(t-.012*(z-2.1))
    twist=f*.057*(z-2.7)
    return ((x*cos(twist)-y*sin(twist))*(1-.112*f),
            (x*sin(twist)+y*cos(twist))*(1-.143*f),
            2.54+(z-2.54)*(1-.056*f)+.139*f+.046*sin(2*pi*t))
poses=13
for frame in range(1,poses-1):
    keypose=core.shape_key_add(name='Pulse %02d'%frame)
    for v,pt in zip(core.data.vertices,keypose.data):pt.co=shape(v.co,frame/(poses-1))
    for j in (-1,0,1):
        keypose.value=int(j==0)
        keypose.keyframe_insert(data_path='value',frame=1+2*(frame+j))
scene.frame_start=1;scene.frame_end=25;scene.frame_set(1)
# Cast bronze dishes with a raised rim and four heraldic tabs.
start()
lathe(0,0,[(0,.463),(.092,.485),(.201,.349),(.348,.252)],2)
lathe(0,0,[(.212,.348),(.271,.354),(.31,.308)],8)
lathe(0,0,[(.31,.225),(.507,.509),(.699,.616),(.735,.586)],11,12)
lathe(0,0,[(.673,.613),(.732,.65),(.793,.65),(.82,.613)],8,12)
lathe(0,0,[(.821,.566),(.85,.474)],5,12)
for i in range(4):
    j=len(verts)
    path([(0,-.46,.039),(0,-.36,.318),(0,-.578,.661),(0,-.625,.808)],[.107,.071,.088,.079],8,5)
    crest(0,-.685,.661,.137,True)
    rotate(j,pi*i/2)
# Asymmetric flame tongues share a bed of glowing coal. Their rings have
# matching vertical samples for continuous displacement in the game.
# The raised coal bed alone clears the one-subtile obstacle threshold.
lathe(0,0,[(.844,.443),(.956,.369)],13,12)
fire_uv={}
for i in range(7):
    j=len(verts)
    a=2*pi*i/6
    h=.687+.213*sin(2*a+.8) if i else 1.12
    offset=.288 if i else 0
    r=.131 if i else .217
    rings=[]
    for t,w,bend in [(0,.83,0),(.16,1,.016),(.36,.841,.009),(.57,.592,-.062),(.78,.33,-.039),(1,.045,.044)]:
        x=offset*(1-.12*t)+bend
        y=.055*sin(7*t+a)*t
        for b in range(6):
            fire_uv[j+len(rings)*6+b]=((i+.5+.41*cos(b*pi/3))/7,.078+.83*t)
        rings.append([(x+r*w*cos(b*pi/3),y+r*w*sin(b*pi/3),.915+h*t) for b in range(6)])
    loft(rings,15)
    rotate(j,a)
bowl=finish('Cinder bowl')

# Wall facing. The scrolled ribs are shallow enough for all four orientations.
start()
for j in range(6):
    x0=-1.5
    for x1 in ([-.78,.743,1.5] if j%2==0 else [.011,1.5]):
        box((x0+x1)/2,.031,j*.666,x1-x0-.017,.299,.654,rng.choice([0,2,3]),.054)
        x0=x1
for sign in [-1,1]:
    x=1.212*sign
    box(x,-.158,0,.523,.483,.513,2,.067)
    box(x,-.139,.491,.364,.312,2.948,3,.022)
    box(x,-.16,3.405,.54,.513,.58,2,.075)
    crest(x,-.415,3.643,.163,True)
    for dx in [-.078,0,.078]:
        box(x+dx,-.314,.522,.05,.066,2.867,14 if dx==0 else 5)
    for j in range(2):
        path([(sign*u,-.201,v-j*.466) for u,v in [(.055,1.502),(.29,1.662),(.511,2.375),(.783,2.804),(1.1,2.992)]],[.141]*5,3,6)
        path([(sign*u,-.221,v) for u,v in [(1.016,1.313+j*.174),(.797,1.313+j*.174),(.63,1.174),(.569,.975),(.569,.311)]],[.069]*5,8)
    box(.575*sign,-.24,.212,.203,.213,.24,9,.027)
box(0,-.163,1.188,.284,.18,2.721,5)
for h in [.884,3.798]:
    box(0,-.285,h,.296,.273,.092,8,.019)
path([(0,-.332,.908),(0,-.332,1.538),(0,-.332,3.47),(0,-.332,3.865)],[.016,.094,.096,.008],14,6)
box(0,-.212,.016,.716,.403,.897,2,.09)
crest(0,-.426,.446,.212,True)
wall=finish('Arterial wall')

# The common project exporter uses a custom format, including a sampled floor.
import runpy
runpy.run_path(str(root/'tools/heart/export.py'))
for k in range(4):
    theta=pi/4+k*pi/2
    item=bowl if k==0 else bowl.copy()
    if k:scene.collection.objects.link(item)
    item.location=(4.85*cos(theta),4.85*sin(theta),.082)
    lamp('Ember','POINT',item.location+Vector((0,0,1.17)),27,(1,.091,.007),.45)
for k in range(3):
    item=wall if not k else wall.copy()
    if k:scene.collection.objects.link(item)
    item.location=(3*(k-1),4.48,.022)
lamp('Ventricular light','POINT',(0,0,1.326),118,(1,.013,.009),.59)
key.location=(-5,-5,8);key.data.energy=982
rim.location=(4,3,7);rim.data.energy=870
cam.location=(5.67,-15.1,10.41)
cam.rotation_euler=(Vector((0,0,1.56))-cam.location).to_track_quat('-Z','Y').to_euler()
cam.data.ortho_scale=14.1
scene.render.resolution_x=1640;scene.render.resolution_y=1320
scene.render.filepath='//studio.png'
scene.cycles.samples=12
scene.cycles.use_denoising=True
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Dungeon Heart.blend'))
bpy.ops.render.render(write_still=True)
