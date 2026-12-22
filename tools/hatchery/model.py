"""Build the Nexus hatchery in Blender units of one subtile."""
import bpy
from math import pi, sin, cos
from mathutils import Vector, Matrix
from pathlib import Path
import random
import runpy

root=Path(__file__).resolve().parents[2]
out=root/'art/hatchery'
(out/'mesh').mkdir(parents=True,exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene=bpy.context.scene
scene.render.engine='CYCLES'
scene.cycles.samples=10
scene.cycles.max_bounces=3
scene.world=bpy.data.worlds.new('Roost')
scene.world.color=(.12,.14,.19)
rng=random.Random(482)
materials=runpy.run_path(str(root/'tools/hatchery/materials.py'))
pavement=materials['studio_material']('litter')
hardware=materials['studio_material']('timber')

glow=hardware.copy()
glass=glow.node_tree.nodes.get('Principled BSDF')
glass.inputs['Emission Color'].default_value=(1,.245,.024,1)
glass.inputs['Emission Strength'].default_value=4.2

geometry=runpy.run_path(str(root/'tools/room_geometry.py'),
                        init_globals=dict(scene=scene,hardware=hardware,glow=glow,wall_names=('Nesting wall',)))
for key in ('verts','face','loft','block','turn','lathe','tube','finish','rotate','boss','emblem','start'):
    globals()[key]=geometry[key]

def egg(x,y,z,r):
    lathe(x,y,[(z+r*h,r*w) for h,w in [(0,.46),(.44,.92),(1,1),(1.78,.82),(2.32,.44),(2.44,.22)]],12,7)

def hay(x,y,z,r,count):
    for i in range(count):
        j=len(verts)
        block(0,r*rng.uniform(.53,.96),z+rng.uniform(-.024,.021),r*.83,.033,.038,rng.choice((2,11,13)),0)
        turn(j,i*2.4+rng.uniform(-.25,.25),x,y)

start()
block(0,0,-.11,3,3,.11,0,0)
floor=finish('Litter',pavement)

start()
block(0,.085,.02,3,.36,3.94,3)
for i in range(11):
    block((i-5)*.269,-.11,.47,.256,.065,3.05,rng.choice((0,0,3)),.012)
for i in range(4):
    block((i-1.5)*.748,-.052,0,.74,.56,.56,4+i%2,.067)
    block((i-1.5)*.748,-.052,3.52,.74,.57,.48,5-i%2,.059)
for s in (-1,1):
    x=s*1.353
    for i in range(4):block(x,-.13,.51+.75*i,.31,.64,.744,4+i%2,.049)
    for z in (.65,3.29):block(x,-.14,z,.336,.679,.128,9,.018)
    emblem(x,-.457,2.9,.21,10)
for z in (.48,1.76,3.113):
    block(0,-.31,z,2.48,.636,.17,1)
    block(0,-.612,z-.019,2.41,.074,.184,2,.012)
    for s in (-1,1):boss(s*.59,-.662,z+.064,.066,9)
for x in (-1.134,0,1.134):
    block(x,-.352,.58,.122,.45,2.61,1,.021)
    for z in (1.76,3.113):
        for s in (-1,1):
            if abs(x+s*.32)<1.2:tube([(x,-.501,z-.348),(x+s*.34,-.501,z)],.073,2,4)
for s in (-1,1):
    for z in (.664,1.948):
        x=s*.574
        lathe(x,-.365,[(z,.265),(z+.081,.361),(z+.124,.279)],13,9)
        hay(x,-.39,z+.128,.34,14)
        for k in range(2):egg(x-.127+k*.265,-.409,z+.104,.133-.015*k)
# Iron cage and hook above the ledge.
tube([(0,-.21,3.62),(0,-.72,3.62),(0,-.72,3.38)],.045,8)
lathe(0,-.72,[(2.88,.124),(3.05,.192),(3.245,.118)],14,8)
for z in (2.846,3.211):lathe(0,-.72,[(z,.18),(z+.064,.192),(z+.171,.054)],8,8)
for k in range(5):
    a=k*2*pi/5
    tube([(cos(a)*r,-.72+sin(a)*r,z) for z,r in [(2.88,.131),(3.05,.195),(3.246,.131)]],.018,8,4)
wall=finish('Nesting wall')

start()
for i in range(6):block(0,0,i*.661,.55,.55,.658,4+i%2,.056)
for z in (.594,3.25):block(0,0,z,.595,.595,.136,9)
for i in range(4):
    j=len(verts)
    emblem(0,-.282,2.82,.252,10)
    turn(j,i*pi/2)
post=finish('End pier')

start()
for s in (-1,1):
    block(.314*s,0,0,.102,.134,2.31,2,.014)
    for z in (.08,2.12):block(.314*s,0,z,.118,.152,.115,8,.011)
for i in range(5):
    z=.229+i*.43
    block(0,0,z,.68,.117,.093,1,.012)
    for s in (-1,1):boss(.314*s,-.07,z+.044,.032,9,.021,6)
rotate(0,'X',-.237,(0,-1.217,0))
ladder=finish('Ladder')

start()
for s in (-1,1):
    for t in (-1,1):
        x,y=s*.777,t*.61
        block(x,y,0,.296,.292,.251,4)
        block(x,y,.19,.2,.2,1.451,1)
        block(x,y,.47,.23,.23,.137,9)
    for i in range(5):block(.754*s,(i-2)*.232,.598,.139,.218,.978,i%2,.023)
    block(s*.565,-.612,.56,.319,.154,.986,1)
    block(s*.395,-.705,.59,.117,.157,.78,2)
    tube([(s*.407,-.73,1.232),(s*.236,-.73,1.49)],.076,2,4)
    block(0,s*.615,1.44,1.687,.197,.155,2)
    for i in range(4):
        block(0,s*.605,1.59+.133*i,1.438-.374*i,.136,.143,0,.015)
    # Slate courses lap towards the eaves.
    j=len(verts)
    block(s*.62,0,-.076,1.273,1.73,.11,3)
    for i in range(3):
        for k in range(5):
            block(s*(1.045-i*.401),(k-2)*.356,.039*i,.491,.345,.081,6+((i+k)%2),.023)
    for t in (-1,1):block(s*.641,t*.91,-.086,1.34,.115,.191,1)
    rotate(j,'Y',s*.594,(0,0,2.116))
block(0,0,2.085,.182,1.983,.181,2)
emblem(0,-1.004,2.126,.218,9)
block(0,0,.434,1.733,1.345,.176,1)
block(0,0,.617,1.353,.967,.853,15)
hay(0,-.54,.643,.294,16)
j=len(verts)
block(0,-.53,-.067,.698,1.11,.098,1)
for i in range(4):
    block(0,-.136-i*.264,.03,.73,.105,.066,2,.014)
    for s in (-1,1):lathe(s*.282,-.136-i*.264,[(.095,.03),(.112,.025)],8,5)
rotate(j,'X',.54,(0,-.658,.582))
coop=finish('Hen house')

start()
for s in (-1,1):
    block(.641*s,0,.01,.174,.591,.625,0)
    block(0,.267*s,.213,1.542,.088,.394,2)
    for t in (-1,1):
        block(t*.606,.273*s,.198,.128,.105,.418,8)
        boss(.606*t,-.33,.514,.034,9)
block(0,0,.242,1.316,.48,.261,13)
for i in range(84):
    x,y=rng.uniform(-.556,.556),rng.uniform(-.208,.208)
    z=.539-.09*((x/.61)**2+(y/.26)**2)
    lathe(x,y,[(z,.069),(z+.09,.046)],rng.choice((2,9,11,11,12)),5)
emblem(0,-.32,.417,.164,9)
trough=finish('Trough')

def wicker(r,z,h):
    lathe(0,0,[(0,r*.726),(z+h*.77,r*.947),(z+h*.85,r*.72)],0,16)
    for i in range(5):
        d=r*(.805+.043*i)
        tube([(d*cos(a),d*sin(a),z+i*h*.22+.023*cos(a*10+i*pi))
              for a in [k*pi/20 for k in range(40)]],h*.157,1+i%2,5,True)
    for i in range(8):
        a=pi*i*.25
        tube([(d*cos(a)*r,d*sin(a)*r,z+v*h) for d,v in ((.827,0),(1.05,.886),(.94,1.01),(.79,.8))],.043,13,5)

start()
wicker(.83,.045,.231)
hay(0,0,.234,.96,37)
for x,y in [(-.213,-.122),(.19,-.116),(0,.223)]:egg(x,y,.212,.192)
nest=finish('Wicker nest')

start()
wicker(.536,.06,.544)
for i in range(5):egg(.273*cos(i*1.257),.273*sin(i*1.257),.468,.157)
egg(0,0,.569,.17)
for s in (-1,1):tube([(s*.508,.212*cos(a*.314),.555+.354*sin(a*.314)) for a in range(11)],.041,2)
boss(0,-.514,.389,.184,3)
emblem(0,-.562,.389,.151)
basket=finish('Egg basket')

start()
block(0,0,-.041,3,.269,.152,1)
for s in (-1,1):
    block(s*.93,0,.09,1.112,.241,.06,2,.016)
    block(s*1.374,0,.112,.176,.249,.064,8,.017)
block(0,0,.097,.808,.287,.046,15,.009)
for i in range(-3,4):block(i*.111,0,.14,.059,.309,.049,8,.011)
drain=finish('Drain')

start()
for s in (-1,1):
    x=.898*s
    block(x,0,0,.197,.211,1.119,1)
    block(x,0,.931,.217,.23,.143,2)
    emblem(x,-.115,.948,.136)
for z in (.16,.431,.746):
    block(0,0,z,1.676,.109,.129,1,.022)
    for s in (-1,1):boss(s*.773,-.058,z+.06,.058,8)
tube([(-.765,.039,.171),(.771,.039,.866)],.068,2,4)
gate=finish('Gate')

runpy.run_path(str(root/'tools/hatchery/export.py'))
def copy(ob,x,y,z=0,a=0,scale=1):
    obj=ob.copy()
    scene.collection.objects.link(obj)
    obj.hide_render=False
    obj.hide_set(False)
    obj.location=(x,y,z)
    obj.rotation_euler.z=a
    obj.scale=(scale,)*3
for ob in (floor,wall,post,ladder,coop,trough,nest,basket,drain,gate):
    ob.hide_render=True
    ob.hide_set(True)
for x in (-3,0,3):
    for y in (0,3):copy(floor,x,y)
    copy(wall,x,4.41)
    copy(drain,x,-1.32)
    data=bpy.data.lights.new('Lamp','POINT')
    data.energy=38;data.color=(1,.42,.09)
    lamp=bpy.data.objects.new('Lamp',data);scene.collection.objects.link(lamp)
    lamp.location=(x,3.36,3.02)
copy(ladder,.62,4.41)
copy(coop,-2.69,1.5)
copy(basket,3,2.79)
copy(nest,.15,.42)
copy(gate,2.79,1.24)
copy(trough,2.97,-.56)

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
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Hatchery.blend'))
bpy.ops.render.render(write_still=True)
