"""The Keeper’s lockup. One Blender unit is one navigable subtile."""
from pathlib import Path
from math import pi, sin, cos
from mathutils import Vector
import bpy
import random
import runpy

root = Path(__file__).resolve().parents[2]
out = root/'art/prison'
(out/'mesh').mkdir(parents=True,exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = 'CYCLES'
scene.cycles.samples = 12
scene.cycles.max_bounces = 3
scene.world = bpy.data.worlds.new('Vesper')
scene.world.color = (.095,.119,.18)
rng = random.Random(343)
studio = runpy.run_path(str(root/'tools/prison/materials.py'))['studio_material']
hardware = studio('ironwork')
glow = hardware.copy()
glass = glow.node_tree.nodes.get('Principled BSDF')
glass.inputs['Emission Color'].default_value = (1,.33,.06,1)
glass.inputs['Emission Strength'].default_value = 5
geometry = runpy.run_path(str(root/'tools/room_geometry.py'),
    init_globals=dict(scene=scene,hardware=hardware,glow=glow,wall_names=('Turnkey wall','Lamp bay','Cut stone')))
for key in ('verts','face','loft','block','turn','lathe','tube','finish','rotate','boss','emblem','start'):
    globals()[key] = geometry[key]

def loop(x,y,z,r,width,m=9,n=12):
    tube([(x+r*cos(i*2*pi/n),y,z+r*sin(i*2*pi/n)) for i in range(n)],width,m,6,True)

def lock(x,y,z,size):
    j=len(verts)
    loop(0,0,.143,.106,.029,11)
    block(0,0,-.138,.318,.138,.301,9,.026)
    boss(0,-.071,.042,.049,3,.017)
    block(0,-.077,-.068,.051,.024,.106,3,0)
    for a in (-.12,.12):
        for b in (-.1,.115):
            boss(a,-.07,b,.018,5,.012,5)
    for k in range(j,len(verts)):
        a,b,c=verts[k]
        verts[k]=(x+a*size,y+b*size,z+c*size)

def keys(x):
    block(x,-.231,2.073,.2,.156,.308,4)
    boss(x,-.302,2.224,.076,11,.107)
    loop(x,-.39,1.988,.224,.033)
    for i in (-1,0,1):
        j=len(verts)
        loop(0,0,0,.062,.022,9,8)
        block(0,0,-.433,.044,.05,.385,9,0)
        for z in (-.416,-.33):
            block(.044,0,z,.084,.051,.046,9,0)
        rotate(j,'Y',-.176*i,(x+.102*i,-.409,1.75+.029*abs(i)))

def wall(lamp):
    start()
    block(0,.092,0,2.996,.224,3.958,3)
    for i in range(5):
        w=.735 if i%2 else .981
        for k in range(4 if i%2 else 3):
            x=(k-(1.5 if i%2 else 1))*w
            block(x,-.061,.368+i*.636,w-.013,.241,.624,rng.choice((0,1,1,2)),.04)
    for i in (-1,0,1):
        block(i,-.052,0,.991,.49,.382,1,.044)
        block(i,-.052,3.521,.991,.49,.462,2,.058)
    for s in (-1,1):
        block(1.293*s,-.219,.26,.237,.183,3.321,4)
        for z in (.66,1.956,3.269):
            boss(1.293*s,-.303,z,.089,8,.073,6)
        block(1.293*s,-.21,.05,.364,.345,.387,5)
        for z in (.527,3.145):
            boss(.856*s,-.175,z,.124,9,.049,4)
    block(0,-.203,2.91,.534,.157,.569,0)
    emblem(0,-.29,3.163,.205,10)
    if lamp:
        boss(.137,-.176,2.013,.448,4,.112,12)
        tube([(.137,-.208,2.717),(.137,-.53,2.717),(.137,-.53,2.433)],.051,8)
        lathe(.137,-.525,[(1.58,.134),(1.681,.214),(2.222,.21),(2.355,.159)],14,8)
        for i in range(6):
            a=i*pi/3
            block(.137+.21*cos(a),-.525+.21*sin(a),1.65,.043,.045,.648,4,0)
        for z in (1.554,1.817,2.207):
            lathe(.137,-.525,[(z,.228),(z+.061,.248),(z+.092,.227)],8,8)
        lathe(.137,-.525,[(2.292,.264),(2.474,.081)],5,8)
        lathe(.137,-.525,[(1.462,.103),(1.579,.256)],5,8)
    else:
        keys(-.793)
        block(.239,-.191,1.274,1.274,.066,1.386,3,.019)
        for i in range(-2,3):
            lathe(.239+.216*i,-.275,[(1.389,.045),(2.604,.045)],8,7)
        for z in (1.271,2.55):
            block(.239,-.302,z,1.445,.173,.194,8,.025)
            for i in range(-2,3):
                boss(.239+i*.244,-.395,z+.095,.046,11,.026,6)
        for x in (-.462,.94):
            block(x,-.303,1.254,.155,.162,1.49,5,.021)
            for z in (1.372,1.967,2.628):
                boss(x,-.381,z,.051,11,.03,6)
        for z in (1.576,2.24):
            block(-.427,-.393,z,.322,.108,.129,8,.017)
        lock(.856,-.462,1.744,1.39)
    return finish('Lamp bay' if lamp else 'Turnkey wall')

panel,lantern=wall(False),wall(True)
start()
for i in (-1,0,1):
    block(i,-.027,0,.989,.419,.711,0)
    block(i,-.027,.71,.989,.488,.282,1)
for s in (-1,1):
    block(s*1.278,-.215,0,.205,.138,.698,5)
    boss(s*1.278,-.287,.36,.079,8)
low=finish('Cut stone')

def pier(h):
    start()
    for j in range(4):
        block(0,0,h*j/4,.619,.619,h/4-.008,j%2,.04)
    block(0,0,0,.836,.836,.32,1,.053)
    block(0,0,h-.39,.777,.777,.249,5)
    block(0,0,h-.14,.795,.795,.14,2)
    for i in range(4):
        j=len(verts)
        block(0,-.314,.29,.247,.093,h-.667,4,.018)
        for z in (.465,h-.517):
            boss(0,-.36,z,.064,8)
        emblem(0,-.362,h*.516,.188,10)
        turn(j,i*pi/2)
    return finish('Cell corner' if h<3 else 'Raised pier')

column=pier(4)
corner=pier(2.38)

def fence(gate=False, width=3):
    start()
    # Keep the centre of a gateway free right up to the lintel.
    half=width*.5
    for s in (-1,1):
        x=s*(half-.125)
        block(x,0,.082,.244,.307,2.068,4,.028)
        block(x,0,0,.242,.426,.274,1)
        block(x,0,2.078,.243,.417,.226,8)
        for k in (0,pi):
            j=len(verts)
            emblem(0,-.157,1.137,.156,9)
            turn(j,k,x,0)
    block(0,0,1.957,width-.026,.218,.194,8,.024)
    if gate:
        for s in (-1,1):
            block(s*.633,0,0,.185,.286,2.018,8,.019)
            block(s*.984,0,.132,.936,.213,.142,8,.021)
        block(0,0,1.84,1.411,.275,.212,5)
        for k in (0,pi):
            j=len(verts)
            block(0,-.138,1.824,.367,.08,.423,4)
            emblem(0,-.182,2.032,.163,10)
            turn(j,k)
        positions=(-1.102,-.853,.853,1.102)
    else:
        block(0,0,.132,width-.024,.213,.147,8,.023)
        positions=[0] if width==1 else [i*.269 for i in range(-4,5)]
    for x in positions:
        lathe(x,0,[(.232,.057),(1.99,.057)],8,7)
        for z in (.298,1.839):
            lathe(x,0,[(z,.077),(z+.078,.074)],5,7)
    for k in (0,pi):
        j=len(verts)
        for x in positions:
            boss(x,-.107,2.047,.045,11,.024,6)
            boss(x,-.107,.204,.04,11,.024,6)
        turn(j,k)
    return finish('Sally port' if gate else 'Cell bars' if width>1 else 'Single rail')

bars=fence()
gate=fence(True)
single=fence(False,1)

start()
for i in range(-2,3):
    block(0,i*.167,.14,1.829,.158,.106,6 if i%2 else 7,.02)
for s in (-1,1):
    block(s*.715,0,0,.156,.798,.171,7)
    block(s*.771,0,.198,.118,.864,.078,5,.016)
    boss(s*.771,-.427,.214,.033,11,.024)
for i in range(-3,4):
    length=rng.uniform(.621,.774)
    loft([[(-length,k*.115+i*.085,z),(length,k*.115+i*.085,z),
           (length,-k*.115+i*.085,z),(-length,-k*.115+i*.085,z)]
          for z,k in ((.224,-.69),(.303,-1),(.364+rng.random()*.068,-.48))],12)
for _ in range(67):
    x,y=rng.uniform(-.654,.654),rng.uniform(-.332,.332)
    z=rng.uniform(.364,.453)
    sign=1 if x>0 else -1
    tube([(x-.21*sign,y+.07,z-.068),(x,y,z),
          (x+.204*sign,y+rng.uniform(-.082,.082),z-rng.uniform(.029,.16))],.017,rng.choice((6,12,13,13)),4)
bed=finish('Straw pallet')

start()
for i in range(12):
    j=len(verts)
    a=.248
    loft([[(r*cos(t),r*sin(t),z) for r,t in ((r1,-a),(r2,-a),(r2,a),(r1,a))]
          for z,r1,r2 in ((0,.23,.286),(.607,.297,.359))],6 if i%3 else 7)
    turn(j,i*pi/6)
for z,r in ((.069,.3),(.449,.354)):
    tube([(r*cos(a*pi/6),r*sin(a*pi/6),z) for a in range(12)],.046,8,6,True)
lathe(0,0,[(.389,.28),(.474,.298)],15,12)
tube([(.364*cos(i*pi/12),0,.521+.397*sin(i*pi/12)) for i in range(13)],.029,5)
bucket=finish('Water pail')

start()
block(0,0,0,.419,.264,.039,4,.013)
tube([(.18*cos(i*pi/8),-.119+.186*sin(i*pi/8),.066) for i in range(16)],.034,8,6,True)
block(0,.079,.032,.132,.154,.093,5,.012)
for i in range(4):
    j=len(verts)
    block(0,1.165,0,.294,.32,.023,0,.01)
    k=len(verts)
    emblem(0,0,0,.139,9)
    rotate(k,'X',-pi/2,(0,1.165,.023))
    turn(j,i*pi/2)
pull=finish('Hatch pull')

# A separate sliding panel rides on the outside of the accessible bay.
start()
for i in range(-2,3):
    lathe(.238*i,0,[(.125,.044),(1.784,.044)],8,7)
for z in (.088,1.641):
    block(0,0,z,1.133,.137,.132,5,.019)
    for i in range(-2,3):
        boss(i*.238,-.063,z+.062,.036,11,.024,6)
for k in (0,pi):
    j=len(verts)
    block(0,-.049,.906,1.05,.065,.118,4,.013)
    lock(.265,-.112,.822,1.07)
    turn(j,k)
door=finish('Sliding grille')

parts=(panel,lantern,low,column,corner,bars,gate,single,bed,bucket,pull,door)
export=runpy.run_path(str(root/'tools/room_static.py'))['export']
export(out/'mesh/nexus-prison.dat',b'KNPRIS01',[ob.name for ob in parts],384*1024)
start()
block(0,0,-.117,3,3,.117,0,0)
floor=finish('Slate',studio('slate'))
rose=finish('Sump',studio('grate'))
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
    place(panel if x else lantern,x,4.43)
    place(floor,x,3)
    place(rose if x==0 else floor,x,0)
place(pull,0,0)
place(bars,-3,1.81)
place(gate,0,1.81)
place(door,-.818,1.541)
place(bars,3,1.81)
place(bed,-2.513,.083,a=-.16)
place(bucket,2.59,.44)
for x in (-4.42,4.42):
    place(column,x,4.166)
for x,y,z,p,c in [(-3,-4,7,1420,(1,.761,.56)),(4,4,6,990,(.52,.71,1)),
                  (0,3.47,1.97,31,(1,.49,.16))]:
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
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Prison.blend'))
bpy.ops.render.render(write_still=True)
