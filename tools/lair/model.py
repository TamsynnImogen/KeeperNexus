"""Build the Nexus lair in Blender units of one subtile."""
import bpy
from math import pi, sin, cos
from mathutils import Vector, Matrix
from pathlib import Path
import random
import runpy

root=Path(__file__).resolve().parents[2]
out=root/'art/lair'
(out/'mesh').mkdir(parents=True,exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene=bpy.context.scene
scene.render.engine='CYCLES'
scene.cycles.samples=10
scene.cycles.max_bounces=3
scene.world=bpy.data.worlds.new('Moonlit Hall')
scene.world.color=(.12,.14,.19)
rng=random.Random(482)
materials=runpy.run_path(str(root/'tools/lair/materials.py'))
pavement=materials['studio_material']('walnut')
rug=materials['studio_material']('moonrug')
hardware=materials['studio_material']('alcove')

glow=hardware.copy()
glass=glow.node_tree.nodes.get('Principled BSDF')
glass.inputs['Emission Color'].default_value=(1,.245,.024,1)
glass.inputs['Emission Strength'].default_value=4.2

geometry=runpy.run_path(str(root/'tools/room_geometry.py'),
                        init_globals=dict(scene=scene,hardware=hardware,glow=glow,wall_names=('Moon alcove','Curtain arch',)))
for key in ('verts','face','loft','block','turn','lathe','tube','finish','rotate','boss','emblem','start'):
    globals()[key]=geometry[key]

def lamp(x,y,z,s):
    j=len(verts)
    lathe(0,0,[(0,.227),(.071,.247),(.138,.171)],8,8)
    lathe(0,0,[(.117,.156),(.297,.196),(.516,.147)],14,8)
    lathe(0,0,[(.471,.209),(.54,.221),(.683,.079),(.756,.066)],9,8)
    for k in range(5):
        a=k*2*pi/5
        tube([(cos(a)*r,sin(a)*r,h) for h,r in [(.109,.17),(.29,.206),(.491,.159)]],.019,8,4)
    for k in range(j,len(verts)):
        a,b,c=verts[k]
        verts[k]=(a*s+x,b*s+y,c*s+z)

def swag(sign):
    # Each cord follows the curved hem of a folded hanging panel.
    def point(t,v):
        fall=sin(pi*t)
        return (sign*(.018+1.14*t),-.28-.11*fall-.054*cos(v*5*pi+t*1.9),
                3.55-.12*t-(.16+.61*v)*fall-.18*v)
    for k in range(16):
        j=len(verts)
        verts.extend(point(t/16,i/10) for t in (k,k+1) for i in range(11))
        for i in range(10):
            q=j+i
            ids=(q,q+1,q+12,q+11)
            face(ids if sign>0 else ids[::-1],(5,6,5,4,5,6,5,4,4,5)[i])
    tube([point(i/16,1) for i in range(17)],.021,9,5)
    x=sign*1.121
    boss(x,-.36,3.423,.108,9,.105)
    tube([(x,-.41,3.39),(x+sign*.049,-.449,3.051)],.03,9,5)
    lathe(x+sign*.049,-.449,[(2.766,.094),(3.013,.051),(3.06,.06)],5,7)
    lathe(x+sign*.049,-.449,[(2.994,.066),(3.045,.065),(3.08,.031)],11,7)

def panel(lit):
    start()
    block(0,.139,.026,3,.356,3.892,3)
    for i in range(4):
        x=(i-1.5)*.749
        block(x,-.042,0,.744,.587,.53,i%3,.054)
        block(x,-.042,3.53,.743,.636,.47,(i+1)%3,.071)
    for k in range(4):
        for i in range(3):
            block((i-1)*.786,-.026,.54+k*.742,.776,.092,.731,3 if i==1 else 0,.021)
    for side in (-1,1):
        x=side*1.325
        for i in range(4):
            block(x,-.066,.498+i*.757,.349,.576,.751,(i+1)%3,.041)
        for z in (.472,3.387):
            block(x,-.099,z,.374,.627,.137,2)
        emblem(x,-.366,2.673,.229,10)
        block(.879*side,-.148,.49,.273,.286,1.109,1)
        block(.877*side,-.143,1.447,.358,.364,.192,2)
        swag(side)
    # Individual voussoirs frame a recessed arch.
    for i in range(11):
        a,b=(i+.018)*pi/11,(i+.982)*pi/11
        j=len(verts)
        rings=[]
        for z,trim in ((0,0),(.216,0),(.26,.036)):
            rings.append([(r*cos(t),1.602+r*sin(t),z) for r,t in
                ((.717+trim,a+trim*.4),(1.064-trim,a+trim*.4),
                 (1.064-trim,b-trim*.4),(.717+trim,b-trim*.4))])
        loft(rings,i%3)
        rotate(j,'X',pi/2,(0,-.066,0))
    boss(0,-.343,2.514,.241,1,.079,4)
    emblem(0,-.429,2.511,.174,9)
    block(0,-.186,.47,1.563,.428,.141,2)
    if lit:
        block(0,-.172,1.052,.82,.381,.145,7)
        block(0,-.235,1.134,.849,.296,.076,9,.014)
        lamp(0,-.238,1.204,1.083)
    else:
        # A brass crescent suspended under the arch.
        for i in range(14):
            a=pi*(.29+i*1.42/14)
            b=a+pi*1.42/14
            j=len(verts)
            def ray(t):
                w=.018+.129*sin((t/pi-.29)*pi/1.42)
                return [(r*cos(t),r*sin(t),h) for r,h in
                        ((.457-w,0),(.457,0),(.457,.069),(.457-w,.069))]
            loft([ray(a),ray(b)],9)
            rotate(j,'X',pi/2,(0,-.125,1.548))
        emblem(.171,-.161,1.544,.183,11)
    return finish('Moon alcove' if lit else 'Curtain arch')

wall=panel(True)
arch=panel(False)

start()
for i in range(5):
    block(0,0,.799*i,.512,.512,.793,1+i%2,.054)
for z in (.13,.874,3.479):
    block(0,0,z,.578,.578,.16,8)
for i in range(4):
    j=len(verts)
    emblem(0,-.269,2.593,.269,10)
    turn(j,pi*.5*i)
post=finish('Stone jamb')

start()
for x in (-.325,.325):
    for y in (-.264,.264):
        block(x,y,0,.153,.144,.82,7)
        block(x,y,.017,.161,.161,.091,8,.012)
block(0,0,.176,.764,.646,.589,12)
block(0,-.327,.291,.617,.108,.381,7)
emblem(0,-.391,.481,.146,9)
block(0,0,.728,.947,.791,.141,7)
block(.253,0,.863,.265,.808,.033,5,.008)
block(.253,-.417,.291,.265,.047,.597,5,.013)
block(.253,-.445,.334,.263,.017,.052,9,.005)
lamp(-.077,0,.871,1.21)
table=finish('Lantern table')

start()
for i in range(3):
    block(i-1,0,-.024,.994,.315,.092,i,.023)
block(0,-.148,.039,2.995,.041,.045,8,.01)
for s in (-1,1):
    j=len(verts)
    emblem(0,0,0,.132)
    rotate(j,'X',pi/2,(s*1.321,0,.073))
j=len(verts)
emblem(0,0,0,.147,10)
rotate(j,'X',pi/2,(0,0,.073))
border=finish('Inlaid border')
start()
block(0,0,-.096,3,3,.096,0,0)
floor=finish('Boards',pavement)
carpet=finish('Moon carpet',rug)
runpy.run_path(str(root/'tools/lair/export.py'))
def copy(ob,x,y,z=0,a=0,scale=1):
    obj=ob.copy()
    scene.collection.objects.link(obj)
    obj.hide_render=False
    obj.hide_set(False)
    obj.location=(x,y,z)
    obj.rotation_euler.z=a
    obj.scale=(scale,)*3
for ob in (wall,arch,post,table,border,floor,carpet):
    ob.hide_render=True
    ob.hide_set(True)
for x in (-3,0,3):
    copy(floor,x,3)
    copy(carpet if x==0 else floor,x,0)
    copy(border,x,-1.33)
    copy(wall if x else arch,x,4.42)
    light=bpy.data.lights.new('Candle','POINT')
    light.energy=29;light.color=(1,.354,.066)
    lamp_ob=bpy.data.objects.new('Candle',light)
    scene.collection.objects.link(lamp_ob)
    lamp_ob.location=(x,3.779,1.38)
copy(table,0,3.5)
for x in (-4.4,4.4):copy(post,x,4.27)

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
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Lair.blend'))
bpy.ops.render.render(write_still=True)
