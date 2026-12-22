"""The Keeper’s vault of embers. One Blender unit is one navigable subtile."""
from pathlib import Path
from math import pi, sin, cos
from mathutils import Vector
import bpy
import random
import runpy

root = Path(__file__).resolve().parents[2]
out = root/'art/torture'
(out/'mesh').mkdir(parents=True,exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = 'CYCLES'
scene.cycles.samples = 12
scene.cycles.max_bounces = 3
scene.world = bpy.data.worlds.new('Vesper')
scene.world.color = (.095,.119,.18)
rng = random.Random(343)
studio = runpy.run_path(str(root/'tools/torture/materials.py'))['studio_material']
hardware = studio('fittings')
glow = hardware.copy()
glass = glow.node_tree.nodes.get('Principled BSDF')
glass.inputs['Emission Color'].default_value = (1,.33,.06,1)
glass.inputs['Emission Strength'].default_value = 5
geometry = runpy.run_path(str(root/'tools/room_geometry.py'),
    init_globals=dict(scene=scene,hardware=hardware,glow=glow,wall_names=('Wheel bay','Lamp bay','Low course')))
for key in ('verts','face','loft','block','turn','lathe','tube','finish','rotate','boss','emblem','start'):
    globals()[key] = geometry[key]

def hoop(x,y,z,r,w,m,n=16):
    tube([(x+r*sin(i*2*pi/n),y,z+r*cos(i*2*pi/n)) for i in range(n)],w,m,6,True)

def chain(x,z,n):
    for j in range(n):
        p=x+.071*sin(j*pi/(n-1))
        a=.33 if j%2 else 1.73
        tube([(p+.061*cos(a)*sin(i*pi/4),-.366+.061*sin(a)*sin(i*pi/4),
               z-.159*j+.112*cos(i*pi/4)) for i in range(8)],.021,11 if j%2 else 8,4,True)

def wall(lamp):
    start()
    block(0,.08,.01,2.994,.217,3.929,3)
    for i in range(8):
        count=5+i%2
        w=2.392/count
        for j in range(count):
            block((j-(count-1)*.5)*w,-.063,.373+.394*i,w-.011,.198,.388,rng.choice((4,4,5,5,4)),.024)
    for s in (-1,1):
        for i in range(3):
            block(1.303*s,-.109,.316+1.062*i,.383,.445,1.051,i%2,.036)
        for z in (.0,3.489):
            block(s*1.297,-.131,z,.399,.553,.396,1,.042)
        block(s*1.304,-.137,3.317,.383,.491,.164,2)
        emblem(s*1.303,-.343,2.139,.208,10)
        boss(.963*s,-.187,2.944,.128,8,.126,6)
        hoop(s*.963,-.334,2.871,.104,.027,9,10)
    for i in (-1,0,1):
        block(.735*i,-.108,0,.727,.447,.383,1,.039)
        block(.735*i,-.108,3.512,.727,.433,.464,1,.044)
    for i in range(-4,5):
        j=len(verts)
        a,b=i*.243-.117,i*.243+.117
        arc=[(r*sin(t),1.971+r*cos(t)) for r,t in ((1.051,a),(1.051,b),(1.368,b),(1.368,a))]
        loft([[(x,y,z) for x,y in arc] for z in (.17,.297)],i%2)
        rotate(j,'X',pi/2)
    block(0,-.278,3.001,.241,.176,.508,0)
    emblem(0,-.369,3.241,.156,9)
    chain(.964,2.711,8)
    if lamp:
        chain(-.96,2.713,8)
        boss(0,-.169,2.123,.617,0,.097,12)
        tube([(0,-.24,2.814),(0,-.608,2.814),(0,-.608,2.527)],.048,8)
        lathe(0,-.592,[(1.581,.146),(1.734,.233),(2.267,.237),(2.383,.136)],14,8)
        for i in range(6):
            a=i*pi/3
            block(.236*cos(a),-.592+.236*sin(a),1.65,.046,.047,.691,8,0)
        for z in (1.599,1.939,2.219):
            lathe(0,-.592,[(z,.26),(z+.063,.278),(z+.093,.249)],9 if z!=1.939 else 8,8)
        lathe(0,-.592,[(2.303,.281),(2.538,.081)],8,8)
        lathe(0,-.592,[(1.428,.041),(1.623,.26)],15,8)
    else:
        chain(-.969,2.713,6)
        for j in range(8):
            a=j*pi/4
            tube([(0,-.201,1.747),(.953*sin(a),-.201,1.747+.953*cos(a))],.086,8,4)
            tube([(0,-.398,1.747),(.68*sin(a),-.398,1.747+.68*cos(a))],.065,12,6)
            boss(.666*sin(a),-.465,1.747+.666*cos(a),.039,9,.03,5)
        hoop(0,-.398,1.747,.667,.092,12,24)
        boss(0,-.377,1.747,.238,8,.153,12)
        boss(0,-.532,1.747,.169,9,.05)
        emblem(0,-.585,1.747,.139,10)
    return finish('Lamp bay' if lamp else 'Wheel bay')

wheel=wall(False)
lamp=wall(True)
start()
for i in range(-2,3):
    block(i*.596,0,0,.586,.297,.631,4 if i%2 else 5)
    block(i*.596,-.067,.628,.59,.435,.362,1)
for s in (-1,1):
    block(s*1.286,-.142,.013,.359,.374,.851,0)
    emblem(s*1.286,-.334,.478,.167,10)
low=finish('Low course')

start()
for i in range(4):
    block(0,0,i,.663,.663,.99,i%2,.051)
for z in (0,3.57):
    block(0,0,z,.784,.784,.42,1,.048)
for i in range(4):
    j=len(verts)
    emblem(0,-.345,2.314,.243,10)
    turn(j,i*pi/2)
pier=finish('Blackstone pier')

start()
for s in (-1,1):
    for t in (-1,1):
        tube([(s*.652,t*.256,.056),(s*.535,t*.213,.872)],.086,7,5)
        block(s*.66,t*.251,0,.148,.142,.124,8,.019)
    block(0,s*.214,.301,1.219,.087,.11,7,.019)
    block(0,s*.252,.671,1.177,.084,.193,7,.011)
    for x in (-.526,.526):
        boss(x,-.303,.752,.039,11,.027,6)
for i in (-1,0,1):
    block(0,i*.217,.846,1.567,.208,.123,6,.023)
emblem(0,-.302,.747,.112,10)
# Folded cloth, a smith's hammer and blacksmith's tongs.
block(.431,0,.968,.446,.674,.054,13,.014)
for i in range(-2,3):
    block(.431+.084*i,-.339,.491+.036*sin(2*i),.087,.055,.518,13,.011)
emblem(.43,-.375,.782,.105,9)
tube([(.158,-.181,1.069),(.579,.115,1.069)],.056,7)
j=len(verts)
block(0,0,1.013,.191,.345,.167,11,.026)
turn(j,.603,.503,.061)
for s in (-1,1):
    tube([(-.683,.12*s,1.011),(-.283,-.021*s,1.022),(-.14,-.092*s,1.019),
          (-.039,-.036*s,1.015)],.034,8)
lathe(-.283,0,[(1.022,.043),(1.077,.042)],9,6)
# Keep even the hanging brass emblem within the occupied wall strip.
verts[:] = [(x,y*.811,z) for x,y,z in verts]
bench=finish('Smith bench')

start()
for i in range(4):
    j=len(verts)
    tube([(.384,0,.048),(.274,0,.418),(.346,0,.706)],.066,8,4)
    block(.38,0,0,.166,.149,.126,15,.018)
    turn(j,i*pi/2+pi/4)
lathe(0,0,[(.236,.175),(.311,.318),(.53,.374)],15,12)
lathe(0,0,[(.396,.307),(.694,.396),(.914,.324),(1.091,.119)],14,12)
for i in range(10):
    a=2*pi*i/10
    tube([(r*cos(a),r*sin(a),z) for r,z in ((.347,.422),(.423,.747),(.33,.981),(.107,1.124))],.046,8,5)
    j=len(verts)
    boss(0,-.435,.795,.036,9,.036,5)
    turn(j,a)
for z,r in ((.399,.383),(.76,.449),(.871,.418)):
    lathe(0,0,[(z,r),(z+.071,r+.016),(z+.114,r-.008)],8,12)
lathe(0,0,[(1.073,.213),(1.193,.094)],8)
hoop(0,0,1.274,.123,.027,11,12)
emblem(0,-.452,.81,.117,10)
brazier=finish('Caged coals')

# A recessed lift. Negative Z is beneath the dungeon floor.
start()
lathe(0,0,[(-.158,.905),(-.028,.905),(0,.873)],8,32)
lathe(0,0,[(.001,.812),(.012,.79)],0,32)
for i in range(8):
    j=len(verts)
    block(0,.433,.011,.101,.773,.034,15,.009)
    lathe(0,.714,[(.039,.039),(.062,.034)],9,6)
    turn(j,i*pi/4)
lathe(0,0,[(.014,.235),(.062,.217),(.079,.167)],9,8)
j=len(verts)
emblem(0,0,0,.14,10)
rotate(j,'X',-pi/2,(0,0,.081))
tile=finish('Round lift tile')
start()
# Reverse the cylinder winding so the shaft is visible from inside.
loft([[(r*cos(a*pi/16),-r*sin(a*pi/16),z) for a in range(32)]
      for z,r in ((-3.96,.93),(-.016,.93))],3,False)
lathe(0,0,[(-3.994,.956),(-3.965,.956)],3,24)
for i in range(8):
    j=len(verts)
    block(0,.908,-3.91,.067,.036,3.808,8,0)
    turn(j,i*pi/4)
for z in (-.343,-1.277,-2.217):
    tube([(.923*cos(a*pi/12),.923*sin(a*pi/12),z) for a in range(24)],.029,15,5,True)
shaft=finish('Shaft lining')

parts=(wheel,lamp,low,pier,bench,brazier,tile,shaft)
export=runpy.run_path(str(root/'tools/room_static.py'))['export']
export(out/'mesh/nexus-torture.dat',b'KNTORT01',[ob.name for ob in parts],384*1024)
start()
block(0,0,-.117,3,3,.117,0,0)
floor=finish('Brickwork',studio('clinker'))
rose=finish('Inlay',studio('roundel'))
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
    place(wheel if x else lamp,x,4.43)
    place(floor,x,3)
    place(rose if x==0 else floor,x,0)
place(tile,0,0)
place(bench,-2.947,3.689)
place(bench,2.949,3.689)
for x in (-3.17,3.17):
    place(brazier,x,.315)
for x in (-4.42,4.42):
    place(pier,x,4.166)
for x,y,z,p,c in [(-3,-4,7,1420,(1,.761,.56)),(4,4,6,990,(.52,.71,1)),
                  (3.17,.315,.849,18,(1,.324,.072)),(-3.17,.315,.849,18,(1,.324,.072)),(0,3.47,1.97,31,(1,.49,.16))]:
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
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Torture.blend'))
bpy.ops.render.render(write_still=True)
