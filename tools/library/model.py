"""The Keeper's scriptorium. One Blender unit is one navigable subtile."""
from pathlib import Path
from math import pi, sin, cos
from mathutils import Vector
import bpy
import random
import runpy

root = Path(__file__).resolve().parents[2]
out = root/'art/library'
(out/'mesh').mkdir(parents=True,exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = 'CYCLES'
scene.cycles.samples = 12
scene.cycles.max_bounces = 3
scene.world = bpy.data.worlds.new('Vesper')
scene.world.color = (.095,.119,.18)
rng = random.Random(343)
studio = runpy.run_path(str(root/'tools/library/materials.py'))['studio_material']
hardware = studio('bindings')
glow = hardware.copy()
glass = glow.node_tree.nodes.get('Principled BSDF')
glass.inputs['Emission Color'].default_value = (1,.33,.06,1)
glass.inputs['Emission Strength'].default_value = 5
geometry = runpy.run_path(str(root/'tools/room_geometry.py'),
    init_globals=dict(scene=scene,hardware=hardware,glow=glow,wall_names=('Reading niche','Book vault','Illuminated lectern')))
for key in ('verts','face','loft','block','turn','lathe','tube','finish','rotate','boss','emblem','start'):
    globals()[key] = geometry[key]

def bindings(x,y,z,width,n,h,arched=False):
    widths = [rng.uniform(.75,1.34) for _ in range(n)]
    for i,size in enumerate(widths):
        w = width*size/sum(widths)
        mid = x+w/2
        top = h*rng.uniform(.78,1)+(.41*(1-(mid/1.04)**2) if arched else 0)
        depth = y+rng.uniform(-.055,.038)
        block(mid,depth,z,w-.016,.287,top,rng.choice((2,4,5,6,7)),.017)
        for gap in (.072,top-.071):
            block(mid,depth-.146,z+gap,w-.016,.023,.025,9,0)
        if i%3==1:
            boss(mid,depth-.148,z+top*.54,w*.31,11,.017,4)
        elif i%3==2:
            block(mid,depth-.15,z+top*.49,w*.65,.023,.078,8,0)
        x += w

def arch(lamp):
    start()
    block(0,.047,.04,2.994,.25,3.91,0)
    block(0,-.098,.38,2.21,.105,2.56,3)
    for i in range(3):
        block(i-1,-.101,0,.992,.63,.466,i%2,.049)
        block(i-1,-.094,3.58,.994,.64,.417,1-i%2,.053)
    for sign in (-1,1):
        x = sign*1.31
        for k in range(4):
            block(x,-.123,.46+k*.78,.369,.571,.771,k%2,.041)
        for z in (.41,3.353):
            block(x,-.145,z,.38,.65,.155,1)
            block(x,-.475,z+.037,.177,.051,.094,9,.013)
        block(x,-.423,1.49,.324,.074,1.208,0,.025)
        emblem(x,-.467,2.111,.236,10)
        block(1.043*sign,-.211,.45,.134,.395,2.148,7)
    for i in range(13):
        a,b = (i+.017)*pi/13,(i+.983)*pi/13
        j = len(verts)
        loft([[(rx*cos(t),2.46+rz*sin(t),d) for rx,rz,t in
               ((1.017+e,.733+e,a),(1.2-e,1.017-e,a),
                (1.2-e,1.017-e,b),(1.017+e,.733+e,b))]
              for d,e in ((0,0),(.301,0),(.329,.018))],2 if i%2 else 6)
        rotate(j,'X',pi/2,(0,-.102,0))
    for i,z in enumerate((.482,1.209,1.939)):
        block(0,-.312,z,2.181,.481,.106,7,.017)
        block(0,-.556,z+.021,2.139,.027,.029,8,0)
        for sign in (-1,1):
            block(1.039*sign,-.527,z-.046,.108,.122,.221,9,.015)
        if lamp and i==1:
            for sign in (-1,1):
                bindings(-.961 if sign<0 else .456,-.291,z+.107,.505,3,.582)
            lathe(0,-.378,[(1.31,.189),(1.391,.162),(1.44,.116)],9,8)
            lathe(0,-.378,[(1.419,.112),(1.616,.149),(1.73,.089)],14,8)
            lathe(0,-.378,[(1.711,.172),(1.795,.166),(1.877,.052)],8,8)
        else:
            bindings(-.958,-.288,z+.107,1.916,10 if i==0 else 9,.592 if i<2 else .627,i==2)
    boss(0,-.439,3.368,.286,9,.087,4)
    boss(0,-.532,3.368,.227,2,.046,4)
    emblem(0,-.579,3.368,.154,11)
    return finish('Reading niche' if lamp else 'Book vault')

shelf = arch(False)
niche = arch(True)
start()
for k in range(5):
    block(0,0,.798*k,.613,.613,.788,k%2,.047)
for z in (.066,3.479):
    block(0,0,z,.716,.716,.363,1,.045)
    block(0,0,z+.31,.681,.681,.087,9,.018)
for k in range(4):
    j = len(verts)
    emblem(0,-.319,2.109,.309,10)
    turn(j,k*pi/2)
pier = finish('Keystone pier')

def stack(x,y,z,count):
    # Individual leather boards enclose a recessed block of gilt-edged pages.
    for k in range(count):
        j = len(verts)
        cover = (6,4,5,2,12,4)[k]
        base = z+.176*k
        w = (.712,.654,.687)[k%3]
        block(0,0,base+.023,w-.068,.406,.121,13,.008)
        block(0,.201,base+.008,w,.074,.158,cover,.013)
        for dz in (0,.139):
            block(0,0,base+dz,w,.477,.037,cover,.009)
        for sign in (-1,1):
            block(sign*w*.362,.203,base+.014,.045,.087,.147,9,.01)
        turn(j,(-.18,.19,-.088,.084,-.21,.143)[k],x,y)
    top = z+.176*count
    trim = len(verts)
    for sign in (-1,1):
        block(sign*.25,0,top,.025,.443,.016,9,0)
    j = len(verts)
    emblem(0,0,0,.134,11)
    rotate(j,'X',pi/2,(0,0,top+.003))
    turn(trim,(-.18,.19,-.088,.084,-.21,.143)[count-1],x,y)

def scroll(x,y,z):
    tube([(x-.28,y,z),(x+.28,y,z)],.084,13,8)
    tube([(x-.049,y,z),(x+.049,y,z)],.097,2,8)
    tube([(x+.279,y,z),(x+.286,y,z)],.051,8,8)

def folios(count):
    start()
    stack(0,.075,0,count)
    scroll(.048,-.321,.092)
    if count > 3:
        scroll(-.022,-.287,.264)
    return finish('Research folios '+str(count))

books,volumes,tomes = (folios(n) for n in (3,4,6))

start()
for sign in (-1,1):
    x = sign*.903
    for y in (-.308,.308):
        block(x,y,0,.236,.228,.916,7)
        block(x,y,.039,.251,.245,.134,8)
        block(x,y,.734,.267,.261,.178,9)
    scroll(x*.57,-.117,.328)
    scroll(x*.57,.092,.328)
block(0,0,.134,2.034,.808,.128,7)
block(0,0,.742,2.201,.881,.165,12)
block(0,0,.874,2.415,.982,.154,7)
block(0,-.387,.22,.499,.194,.589,12)
emblem(0,-.489,.512,.194,10)
for x in (-1.091,1.091):
    for y in (-.404,.404):
        block(x,y,.868,.238,.191,.171,9,.021)
bindings(-.496,.298,1.032,.992,6,.357)
# An open codex leans on a wedge. Pages curve up at the spine.
j = len(verts)
block(0,0,0,1.098,.656,.082,4,.018)
for sign in (-1,1):
    def page(u,v,h=0):
        return (sign*(.012+.495*u),v,.098+.056*sin(pi*u)+.018*u+h)
    for i in range(6):
        a,b = i/6,(i+1)/6
        q = len(verts)
        verts.extend([page(a,-.291),page(b,-.291),page(b,.291),page(a,.291),
                      page(a,-.291,-.039),page(b,-.291,-.039)])
        face([q,q+1,q+2,q+3][::sign],13)
        face([q+4,q+5,q+1,q][::sign],13)
    for k in range(6):
        y = .192-.074*k
        q = len(verts)
        verts.extend(page(u,v,.005) for u in (.149,.519,.83 if k<5 else .65) for v in (y,y+.014))
        for off in (q,q+2):
            face([off,off+2,off+3,off+1][::sign],8)
rotate(j,'X',.398,(0,-.152,1.172))
# Quill, inkwell and curved reading lamp.
lathe(.811,-.152,[(1.026,.144),(1.173,.127),(1.223,.072)],2,8)
lathe(.811,-.152,[(1.201,.092),(1.243,.092)],9,8)
tube([(.811,-.152,1.211),(1.058,-.112,1.734)],.015,9,4)
j = len(verts)
loft([[(r*cos(t),.034*sin(t),z) for t in (0,pi/2,pi,1.5*pi)]
      for z,r in ((0,.018),(.18,.089),(.391,.014))],13)
rotate(j,'Y',.443,(.9,-.141,1.411))
lathe(-.892,.134,[(1.019,.219),(1.095,.182),(1.153,.077)],9)
tube([(-.892-.006*k,.134,1.137+.125*k) for k in range(6)]+
     [(-.799,.098,1.914),(-.593,.063,1.884),(-.548,.044,1.777)],.037,9,6)
lathe(-.548,.044,[(1.611,.24),(1.743,.161),(1.823,.063)],2)
lathe(-.548,.044,[(1.586,.251),(1.631,.251)],9)
lathe(-.548,.044,[(1.432,.049),(1.493,.113),(1.58,.111),(1.601,.069)],14)
for x in (-.266,.266):
    for y in (-1.224,-.741):
        block(x,y,0,.126,.127,.497,7,.018)
        block(x,y,0,.148,.148,.084,9,.016)
block(0,-.973,.441,.754,.681,.122,9)
block(0,-.973,.531,.79,.724,.18,2,.067)
desk = finish('Illuminated lectern')

start()
lathe(0,0,[(0,.464),(.087,.469),(.155,.38),(.226,.307)],9,8)
lathe(0,0,[(.178,.32),(.632,.215),(.697,.216)],2,8)
lathe(0,0,[(.636,.274),(.744,.248),(.828,.121),(.971,.111)],9,8)
for k in range(4):
    j = len(verts)
    emblem(0,-.266,.398,.129,11)
    turn(j,k*pi/2)
def circle(radius,z,n=24):
    return [(radius*cos(2*pi*i/n),radius*sin(2*pi*i/n),z) for i in range(n)]
j = len(verts)
loft([circle(.465*cos(i*pi/12),.465*sin(i*pi/12),16) for i in range(-5,6)],2)
for angle in (0,pi/3,2*pi/3):
    k = len(verts)
    tube(circle(.471,0),.012,9,4,True)
    rotate(k,'X',pi/2)
    turn(k,angle)
for i in (-1,1):
    tube(circle(.402,i*.233),.012,9,4,True)
    lathe(0,0,[(i*.484-.054,.085),(i*.484+.054,.085)],9,8)
tube(circle(.548,0),.043,9,6,True)
for k in range(8):
    a = k*pi/4
    lathe(.546*cos(a),.546*sin(a),[(-.035,.052),(.019,.061),(.068,.031)],11,5)
rotate(j,'Y',-.354,(0,0,1.528))
j = len(verts)
tube(circle(.609,0),.048,9,6,True)
rotate(j,'X',pi/2,(0,0,1.528))
boss(0,-.593,1.528,.104,11,.044,4)
globe = finish('Celestial sphere')
# The lowered wall is one subtile tall. Give it a single full-size row.
start()
block(0,.044,.02,2.994,.35,.95,3)
for sign in (-1,1):
    block(1.309*sign,-.116,0,.376,.588,.934,0,.044)
    emblem(1.309*sign,-.418,.499,.227,10)
    block(1.086*sign,-.223,.145,.096,.437,.728,9,.013)
block(0,-.115,0,2.31,.627,.171,7)
block(0,-.123,.836,2.995,.64,.153,1,.027)
block(0,-.451,.841,2.327,.051,.076,2,.014)
bindings(-1.019,-.283,.182,2.038,10,.629)
low = finish('Cutaway bookcase')
parts = (shelf,niche,pier,desk,globe,books,low,volumes,tomes)
export = runpy.run_path(str(root/'tools/room_static.py'))['export']
export(out/'mesh/nexus-library.dat',b'KNLIBR02',[ob.name for ob in parts],384*1024)

start()
block(0,0,-.117,3,3,.117,0,0)
floor = finish('Flagstones',studio('slate'))
rose = finish('Quill compass',studio('windrose'))
for ob in (*parts,floor,rose):
    ob.hide_render = True
    ob.hide_set(True)

def place(ob,x,y,z=0,a=0):
    obj = ob.copy()
    scene.collection.objects.link(obj)
    obj.hide_render = False
    obj.hide_set(False)
    obj.location = (x,y,z)
    obj.rotation_euler.z = a

for x in (-3,0,3):
    place(shelf if x else niche,x,4.43)
    place(floor,x,3)
    place(floor if x else rose,x,0)
place(desk,-2.71,1.052)
place(globe,2.72,.647)
place(tomes,1.858,1.246)
place(books,-1.367,1.76)
for x in (-4.42,4.42):
    place(pier,x,4.166)
for x,y,z,p,c in [(-3,-4,7,1420,(1,.761,.56)),(4,4,6,990,(.52,.71,1)),
                  (-3.2,.98,1.42,22,(1,.59,.19)),(0,3.698,1.575,28,(1,.49,.16))]:
    data=bpy.data.lights.new('Lamp','POINT' if p<100 else 'AREA')
    data.energy=p
    data.color=c
    ob=bpy.data.objects.new('Lamp',data)
    scene.collection.objects.link(ob)
    ob.location=(x,y,z)
    if p>=100:
        data.size=5
        ob.rotation_euler=(Vector((0,1.6,1.485))-ob.location).to_track_quat('-Z','Y').to_euler()
cam=bpy.data.objects.new('Camera',bpy.data.cameras.new('Ortho'))
scene.collection.objects.link(cam)
scene.camera=cam
cam.data.type='ORTHO'
cam.location=(4,-14,10)
cam.rotation_euler=(Vector((0,1.67,1.36))-cam.location).to_track_quat('-Z','Y').to_euler()
cam.data.ortho_scale=11.63
scene.render.resolution_percentage=100
scene.render.resolution_x=1440
scene.render.resolution_y=1080
scene.render.filepath='//studio.png'
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Library.blend'))
bpy.ops.render.render(write_still=True)
