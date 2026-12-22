"""Build the Nexus treasury in Blender units of one subtile."""
import bpy
from math import pi, sin, cos
from mathutils import Vector, Matrix
from pathlib import Path
import random
import runpy

root=Path(__file__).resolve().parents[2]
out=root/'art/treasury'
(out/'mesh').mkdir(parents=True,exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene=bpy.context.scene
scene.render.engine='CYCLES'
scene.cycles.samples=10
scene.cycles.max_bounces=3
scene.world=bpy.data.worlds.new('Vault')
scene.world.color=(.12,.14,.19)
rng=random.Random(482)
materials=runpy.run_path(str(root/'tools/treasury/materials.py'))
pavement=materials['studio_material']('floor')
hardware=materials['studio_material']('fittings')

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

def finish(name):
    mesh=bpy.data.meshes.new(name)
    mesh.from_pydata(verts,[],faces);mesh.update()
    floor_tile=name=='Vault pavement'
    mesh.materials.append(pavement if floor_tile else hardware)
    uv=mesh.uv_layers.new(name='Treasury atlas')
    for poly,m in zip(mesh.polygons,slots):
        if floor_tile:
            for li,vi in zip(poly.loop_indices,poly.vertices):
                x,y,z=verts[vi]
                uv.data[li].uv=(.5+x/3,.5+y/3)
            continue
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

def coin(x,y,z,r=.109,a=0):
    j=len(verts)
    lathe(0,0,[(0,r),(.03,r)],rng.choice((8,9,9)),8)
    rotate(j,'Y',a,(x,y,z))

# A stitched purse gathered into pleats above a double drawcord.
start()
rings=[]
for z,r in [(0,.441),(.08,.575),(.31,.662),(.58,.59),(.85,.41),(1.01,.262),
                 (1.17,.242),(1.36,.382),(1.424,.43),(1.445,.366),(1.29,.207)]:
    ring=[]
    for i in range(32):
        a=i*pi/16
        w=sin(7*a+.63*z)+.35*cos(4*a-1.86*z)
        radius=r*(1+w*(.072+.102*max(0,(z-.5)/.94)))
        ring.append((radius*cos(a)+.095*z*z-.115*z,.91*radius*sin(a),z+.051*w*max(0,2*z-1.88)))
    rings.append(ring)
loft(rings,5)
lathe(.012,0,[(1.281,.195),(1.305,.204)],6,12)
for k in range(4):
    coin(.043+.087*cos(k*pi/2),.087*sin(k*pi/2),1.305+.012*k,.082,.28*sin(k))
for side in (-1,1):
    tube([(.298*cos(a),.275*sin(a),1.062+side*.044+.015*sin(9*a+side))
          for a in [i*pi/20 for i in range(40)]],.052,8 if side<0 else 9,5,True)
    x=.51+.105*side
    tube([(.15,-.245,1.14),(.336,-.193,1.16),(x-.07,-.214,.942),(x,-.301,.762)],.035,8)
    lathe(x,-.301,[(.61,.067),(.65,.077),(.767,.048)],9,7)
boss(.22,-.242,1.09,.106,8,.115)
boss(0,-.542,.435,.237,11,.065,8)
emblem(0,-.612,.435,.2)
for x,y in [(.72,.19),(.48,-.622),(.697,-.453),(-.767,-.04)]:coin(x,y,0)
bag=finish('Drawstring purse')

# Four courses, tapered sides, polished top arrises and struck seals.
start()
for row in range(4):
    for i in range(4-row):
        j=len(verts)
        loft([[(s*w,t*d,z) for s,t in [(-1,-1),(1,-1),(1,1),(-1,1)]]
              for z,w,d in [(0,.219,.513),(.026,.24,.538),(.284,.179,.454),(.322,.144,.428)]],8,edge=9)
        for s in (-1,1):
            k=len(verts)
            emblem(0,0,0,.115,11)
            rotate(k,'X',-.3,(0,-.499,.151))
            if s<0:turn(k,pi)
        turn(j,rng.uniform(-.029,.029),(i-1.5+.5*row)*.493,0)
        for k in range(j,len(verts)):
            x,y,z=verts[k]
            verts[k]=(x,y,z+row*.322)
for x,y,n in [(.53,-.843,6),(.81,-.711,3),(.28,-.947,1),(-.59,-.713,1),(-.82,-.813,1),(-1.02,.39,1)]:
    for i in range(n):coin(x+.014*sin(i),y,i*.032)
bars=finish('Stamped ingots')

# Open coffer, with wood staves, iron feet and a barrel lid on its rear hinge.
start()
block(0,0,.083,1.858,1.078,.18,6)
for s in [-1,1]:
    for i in range(3):
        block(0,s*.54,.189+i*.214,1.86,.13,.214,12,.013)
        block(s*.88,0,.189+i*.214,.134,1.05,.214,12,.013)
    for z in [.108,.797]:
        block(0,s*.563,z,1.993,.16,.128,11,.021)
        block(s*.914,0,z,.157,1.038,.128,6,.021)
    for t in [-1,1]:
        block(s*.834,t*.519,.049,.205,.227,.857,11,.027)
        block(s*.834,t*.519,0,.286,.306,.24,6,.034)
        block(s*.834,t*.519,.724,.259,.286,.209,8,.028)
    for z in [.141,.834]:
        boss(s*.834,-.668,z,.053,9)
    block(s*.689,-.631,.45,.252,.048,.081,8,.008)
    block(s*.82,-.648,.46,.103,.055,.222,9,.008)
    block(s*.973,0,.462,.059,.46,.23,8,.018)
block(0,-.632,.18,.543,.071,.642,6,.027)
emblem(0,-.688,.5,.274)
block(0,-.693,.757,.175,.067,.154,8,.016)
boss(0,-.728,.818,.044,6)
lid=len(verts)
for i in range(5):
    y=-(i+.5)*.242
    j=len(verts)
    block(0,0,0,1.88,.272,.111,12,.018)
    rotate(j,'X',(.64-i*.32),(0,y,.21*sin((i+.5)*pi/5)))
for x in [-.89,-.602,.602,.89]:
    tube([(x,-1.21*i/8,.132+.21*sin(i*pi/8)) for i in range(9)],.083,8 if abs(x)<.8 else 6,6)
for y in (0,-1.21):
    block(0,y,-.02,1.99,.125,.233,6,.03)
    for x in (-.81,-.37,.37,.81):boss(x,y-.067,.09,.044,9)
block(0,-1.224,-.073,.336,.159,.315,8,.023)
emblem(0,-1.309,.092,.119,6)
rotate(lid,'X',-1.147,(0,.523,.879))
# A mound of visible coins entirely inside the open box.
lathe(0,0,[(.768,.492),(.923,.462),(1.112,.146)],8,10)
for row in range(5):
    for i in range(8):
        x=(i-3.5)*.206+rng.uniform(-.039,.039)
        y=(row-2)*.183+rng.uniform(-.03,.03)
        z=.892+.229*max(0,1-(x/.78)**2-(y/.47)**2)
        coin(x,y,z,.128,rng.uniform(-.52,.52))
for x,y in [(-.44,-.816),(-.235,-.936),(.116,-.823),(.327,-.921),(.536,-.786),(.995,.164)]:
    coin(x,y,0)
chest=finish('Open coffer')

# Staggered paving and a separate perimeter rail shared across arbitrary room shapes.
start()
block(0,0,-.027,3,3,.05,7,0)
for row,breaks in enumerate(materials['rows']):
    for a,b in zip(breaks,breaks[1:]):
        block((a+b)/2,row-1,.019,b-a-.014,.986,.057,1,.042)
floor=finish('Vault pavement')

start()
block(0,1.387,.06,2.99,.211,.048,6,.013)
for i in range(10):
    block((i-4.5)*.295,1.387,.092,.289,.154,.046,8,.013)
block(-1.381,1.381,.085,.226,.226,.075,9,.022)
j=len(verts)
emblem(0,0,0,.094,6)
rotate(j,'X',-pi/2,(-1.381,1.381,.158))
rail=finish('Brass boundary')

start()
lathe(0,0,[(0,1.213),(.05,1.185),(.066,1.139)],1,24)
lathe(0,0,[(.06,.983),(.082,.952)],8,24)
lathe(0,0,[(.081,.899),(.094,.89)],11,24)
for i in range(12):
    a=(i+.5)*pi/6
    lathe(1.056*cos(a),1.056*sin(a),[(.062,.063),(.094,.058),(.111,.04)],9,6)
plate=finish('Riveted plinth')

start()
for i in range(6):
    for a,b in zip([-1.5,-.5,.5],[-.5,.5,1.5]):
        block((a+b)/2,.035,i*.665,.995,.339,.659,[2,0,1,3,2][(i+int(2*a))%5],.043)
for z in (.875,2.668):
    block(0,-.169,z,2.99,.172,.344,11,.031)
    for x in (-1.08,-.66,.66,1.08):boss(x,-.251,z+.161,.109,8,.075)
    for x in (-.86,.86):
        for s in (-1,1):
            j=len(verts)
            block(.074*s,0,0,.141,.048,.135,8,.012)
            rotate(j,'Y',s*.211,(x,-.177,z+.599))
for x in (-1.303,1.303):
    block(x,-.154,0,.374,.433,4,2,.056)
    for z in (0,.425,1.66,3.42,3.795):
        block(x,-.162,z,.423,.516,.198,3,.033)
    emblem(x,-.38,2.799,.25,10)
panel=finish('Strapped masonry')

# The locking mechanism sits proud of the reinforced courses.
start()
for i in range(9):
    a=(i+.5)*pi/9
    j=len(verts)
    block(0,0,0,.413,.265,.346,3 if i%2 else 2,.031)
    rotate(j,'Y',pi/2-a,(1.014*cos(a),-.279,2.007+1.014*sin(a)))
for r,y,m,d in [(1.095,-.165,6,.173),(1.014,-.317,8,.122),(.90,-.409,11,.102),(.796,-.46,6,.072),(.521,-.512,8,.142),(.394,-.645,6,.077)]:
    boss(0,y,2.006,r,m,d,24)
for k in range(8):
    a=k*pi/4
    j=len(verts)
    lathe(0,0,[(.429,.079),(.712,.077),(.729,.118),(.833,.119),(.876,.094)],9,8)
    rotate(j,'Y',a,(0,-.575,2.006))
    boss(.953*cos(a+.196),-.424,2.006+.953*sin(a+.196),.048,9,.05)
emblem(0,-.728,2.006,.336)
wheel=finish('Combination lock')

start()
block(0,0,0,.501,.501,3.984,2,.063)
for z,m in [(0,3),(.34,8),(1.485,11),(3.14,8),(3.62,3)]:
    block(0,0,z,.612,.612,.38 if m==3 else .109,m,.025)
for i in range(4):
    j=len(verts)
    emblem(0,-.258,2.46,.294,10)
    turn(j,i*pi/2)
post=finish('Vault pier')

start()
for x in (-.775,.775):
    block(x,0,0,.237,.487,.644,12,.022)
    block(x,0,0,.305,.562,.169,11,.02)
    block(x,0,.504,.301,.631,.155,8,.02)
block(0,0,.568,2.074,.654,.211,12,.037)
block(0,0,.538,1.956,.61,.068,11,.014)
emblem(0,-.341,.669,.162)
lathe(0,0,[(.774,.246),(.856,.249),(.943,.093),(1.473,.06),(1.526,.134),(1.68,.071)],11)
block(0,0,1.491,1.631,.093,.095,8,.021)
boss(0,-.077,1.541,.172,8,.104,4)
emblem(0,-.183,1.541,.114,6)
for s in (-1,1):
    x=s*.691
    boss(x,-.05,1.54,.071,9)
    lathe(x,0,[(.916,.127),(.977,.244),(1.083,.288),(1.095,.262),(1.014,.163)],8,14)
    for i in range(3):
        a=(i+.25)*2*pi/3
        tube([(x,0,1.509),(x+.271*cos(a),.271*sin(a),1.079)],.017,9,5)
scales=finish('Assay scales')

runpy.run_path(str(root/'tools/treasury/export.py'))
def copy(ob,x,y,z=0,a=0,scale=1):
    obj=ob.copy()
    scene.collection.objects.link(obj)
    obj.hide_render=False
    obj.hide_set(False)
    obj.location=(x,y,z)
    obj.rotation_euler.z=a
    obj.scale=(scale,)*3
for ob in (floor,rail,plate,bag,bars,chest,panel,wheel,post,scales):
    ob.hide_render=True
    ob.hide_set(True)
for x in (-3,0,3):
    for y in (0,3):
        copy(floor,x,y)
        copy(rail,x,y if y==0 else y-.49,0,pi if y==0 else 0)
        if y==0:copy(plate,x,y,.078,scale=.75)
    copy(panel,x,4.41)
    if x==0:copy(wheel,x,4.41)
    else:copy(scales,x,3.54,.077)
for i,ob in enumerate((bag,bars,chest)):copy(ob,3*(i-1),0,.149,scale=(.63,.6825,.75)[i])
copy(post,-4.42,4.23)
copy(post,4.42,4.23)
for x,y,z,p,c in [(-4,-5,8,1650,(1,.74,.53)),(4,4,6,770,(.52,.72,1)),(0,-1.3,2.61,137,(1,.69,.36))]:
    data=bpy.data.lights.new('Glow','POINT' if x==0 else 'AREA')
    data.energy=p;data.color=c
    ob=bpy.data.objects.new('Glow',data);scene.collection.objects.link(ob)
    ob.location=(x,y,z)
    if x:
        data.size=5
        ob.rotation_euler=(Vector((0,1.6,1.485))-ob.location).to_track_quat('-Z','Y').to_euler()
cam=bpy.data.objects.new('Camera',bpy.data.cameras.new('Ortho'))
scene.collection.objects.link(cam);scene.camera=cam;cam.data.type='ORTHO'
cam.location=(3,-14,10)
cam.rotation_euler=(Vector((0,1.6,1.48))-cam.location).to_track_quat('-Z','Y').to_euler()
cam.data.ortho_scale=12.9
scene.render.resolution_percentage=100
scene.render.resolution_x=1440;scene.render.resolution_y=1080
scene.render.filepath='//studio.png'
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Treasury.blend'))
bpy.ops.render.render(write_still=True)
