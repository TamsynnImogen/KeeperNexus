"""The Keeper’s drill yard. One Blender unit is one navigable subtile."""
from pathlib import Path
from math import pi, sin, cos
from mathutils import Vector
import bpy
import random
import runpy

root = Path(__file__).resolve().parents[2]
out = root/'art/training'
(out/'mesh').mkdir(parents=True,exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = 'CYCLES'
scene.cycles.samples = 12
scene.cycles.max_bounces = 3
scene.world = bpy.data.worlds.new('Vesper')
scene.world.color = (.095,.119,.18)
rng = random.Random(343)
studio = runpy.run_path(str(root/'tools/training/materials.py'))['studio_material']
hardware = studio('gear')
glow = hardware.copy()
glass = glow.node_tree.nodes.get('Principled BSDF')
glass.inputs['Emission Color'].default_value = (1,.33,.06,1)
glass.inputs['Emission Strength'].default_value = 5
geometry = runpy.run_path(str(root/'tools/room_geometry.py'),
    init_globals=dict(scene=scene,hardware=hardware,glow=glow,wall_names=('Padded wall','Lamp bay','Low rail')))
for key in ('verts','face','loft','block','turn','lathe','tube','finish','rotate','boss','emblem','start'):
    globals()[key] = geometry[key]

def pads(z,h):
    for i in range(-2,3):
        x = .453*i
        block(x,-.215,z,.444,.211,h,4,.032)
        block(x,-.313,z+.043,.389,.079,h-.083,5 if i%2 else 4,.031)
        for s in (-1,1):
            for t in (z+.102,z+h-.102):
                boss(x+.155*s,-.348,t,.035,8,.024,5)
        if i<2:
            for s in (-1,1):
                tube([(x+.226+s*.078,-.357,z+h*.5-.089),(x+.226-s*.078,-.357,z+h*.5+.089)],.015,12,4)

def wall(lit):
    start()
    block(0,.06,0,2.994,.29,3.97,0)
    for i in range(-5,6):
        block(.207*i,-.104,1.29,.201,.111,2.166,6 if i%3 else 7,.014)
    for s in (-1,1):
        for rise in (0,.309):
            j=len(verts)
            block(0,0,0,1.21,.028,.147,10,.009)
            rotate(j,'Y',-s*.467,(s*.573,-.173,1.747+rise))
        for i in range(5):
            block(s*1.31,-.096,i*.764+.102,.371,.497,.756,i%2,.044)
        for z in (0,.368,3.434,3.64):
            block(s*1.31,-.112,z,.38,.604,.36 if z in (0,3.64) else .139,1,.03)
        emblem(s*1.31,-.353,2.266,.172,9)
    for i in range(-2,3):
        block(i*.59,-.119,3.651,.581,.414,.345,1,.046)
        block(i*.46,-.178,0,.453,.39,.312,1,.024)
    # Voussoirs over the timber inset.
    for i in range(-4,5):
        j=len(verts)
        def arc(a,r):
            return (r*sin(a),1.553+r*cos(a))
        a,b = .165*i-.08,.165*i+.08
        r = 1.43 if i else 1.349
        R = 1.726 if i else 2.061
        pts = (arc(a,r),arc(b,r),arc(b,R),arc(a,R))
        loft([[(x,y,d) for x,y in pts] for d in (.176,.335 if i else .391)],1 if i%2 else 0)
        rotate(j,'X',pi/2)
    emblem(0,-.399,3.353,.179,9)
    pads(.316,1.123)
    if lit:
        boss(0,-.154,2.456,.38,8,.066)
        tube([(0,-.21,2.75),(0,-.442,2.75),(0,-.453,2.59)],.047,8)
        lathe(0,-.449,[(1.862,.083),(1.974,.177),(2.36,.177),(2.466,.102)],14,8)
        for z in (1.88,2.348):
            lathe(0,-.449,[(z,.19),(z+.078,.21),(z+.128,.139)],9,8)
        lathe(0,-.449,[(2.463,.163),(2.611,.068)],8,8)
        for s in (-1,1):
            block(s*.122,-.572,1.99,.033,.034,.374,8,0)
    else:
        boss(0,-.169,2.242,.598,8,.134,20)
        boss(0,-.266,2.242,.511,10,.071,20)
        for i in range(12):
            a=i*pi/6
            boss(.53*sin(a),-.286,2.242+.53*cos(a),.03,9,.03,5)
        emblem(0,-.339,2.242,.457,9)
        boss(0,-.364,2.242,.182,8,.106,12)
        boss(0,-.46,2.242,.102,11,.071)
    return finish('Lamp bay' if lit else 'Padded wall')

panel,light = wall(False),wall(True)
start()
block(0,-.046,0,2.99,.34,.961,0)
pads(.149,.804)
block(0,-.129,.893,2.994,.521,.107,7)
low=finish('Low rail')

start()
for i in range(5):
    block(0,0,.8*i,.636,.636,.792,i%2,.054)
for z in (0,.406,3.42,3.64):
    block(0,0,z,.741,.741,.356 if z in (0,3.64) else .147,1,.036)
for i in range(4):
    j=len(verts)
    emblem(0,-.323,2.259,.21,9)
    turn(j,pi*i/2)
pier=finish('Ashlar pier')

start()
for s in (-1,1):
    tube([(.81*s,0,.064),(.694*s,0,1.53)],.106,6,6)
    block(.8*s,0,0,.268,.448,.147,7)
    for z in (.248,1.314):
        x=(.814-.08*z)*s
        block(x,0,z,.206,.266,.156,8,.022)
        boss(x,-.127,z+.07,.048,9)
for z in (.132,.69,1.091,1.37):
    block(0,.019,z,1.528,.137,.092,7,.019)
block(0,0,1.347,.308,.243,.261,8)
emblem(0,-.13,1.478,.126,9)
for i in range(4):
    x=(i-1.5)*.32
    lathe(x,-.135,[(.338,.013),(.519,.084),(1.098,.089)],11,4)
    block(x,-.135,1.067,.267,.098,.071,9,.018)
    lathe(x,-.135,[(1.129,.044),(1.341,.043)],4,6)
    lathe(x,-.135,[(1.322,.057),(1.398,.06),(1.431,.03)],9,6)
rack=finish('Blunted swords')

def footing(h):
    start()
    lathe(0,0,[(0,.476),(.077,.492),(.31,.406),(.361,.328)],0,8)
    lathe(0,0,[(.044,.489),(.102,.495)],8,8)
    lathe(0,0,[(.353,.219),(h,.139)],6,10)
    lathe(0,0,[(.331,.247),(.448,.231),(.491,.18)],8)
    for i in range(4):
        j=len(verts)
        block(0,-.407,.058,.266,.116,.268,1,.021)
        emblem(0,-.466,.193,.114,9)
        turn(j,i*pi/2)

footing(.513)
plinth=finish('Dummy footing')
start()
lathe(0,0,[(.429,.138),(1.54,.139)],6,10)
lathe(0,0,[(.733,.267),(.839,.331),(1.286,.363),(1.434,.302),(1.548,.213)],5,12)
for z,r in ((.77,.334),(1.027,.365),(1.361,.379)):
    lathe(0,0,[(z,r),(z+.088,r)],4,12)
    for i in (-1,0,1):
        j=len(verts)
        boss(0,-r,z+.043,.029,9,.021,5)
        turn(j,i*.524)
for s in (-1,1):
    j=len(verts)
    lathe(0,0,[(.28,.155),(.58,.12),(.771,.168)],12,8)
    for d in (.363,.554):
        lathe(0,0,[(d,.165),(d+.084,.159)],4,8)
    for i in range(10):
        a=i*pi/5
        tube([(.095*cos(a),.095*sin(a),.647),(.16*cos(a),.16*sin(a),rng.uniform(.778,.858))],.023,12+i%2,4)
    rotate(j,'Y',s*pi/2,(0,0,1.377))
    j=len(verts)
    block(0,0,0,.092,.528,.133,4,.02)
    rotate(j,'Y',s*.35,(.238*s,0,1.398))
for i in range(20):
    a=i*pi/10
    tube([(.268*cos(a),.268*sin(a),.819),(.338*cos(a),.338*sin(a),rng.uniform(.594,.713))],.046,12+i%2,4)
lathe(0,0,[(1.473,.154),(1.596,.213),(1.722,.21),(1.807,.154),(1.994,.229)],12,12)
for z in (1.49,1.767):
    lathe(0,0,[(z,.188),(z+.059,.191)],4,10)
for i in range(13):
    a=i*2*pi/13
    tube([(.135*cos(a),.135*sin(a),1.822),(.213*cos(a),.213*sin(a),rng.uniform(1.961,2.061))],.039,12+i%2,4)
for i in (0,pi):
    j=len(verts)
    emblem(0,-.362,1.242,.137,9)
    turn(j,i)
dummy=finish('Straw man')

footing(1.804)
for z in (.706,1.392,1.784):
    lathe(0,0,[(z,.201),(z+.107,.193),(z+.146,.152)],8)
lathe(0,0,[(1.917,.144),(1.995,.061)],9)
emblem(0,-.192,1.104,.132,9)
axle=finish('Fixed axle')
start()
block(0,0,1.462,1.488,.162,.185,6,.024)
tube([(-.646,0,1.616),(-.646,0,1.147)],.032,12)
lathe(-.646,0,[(.561,.086),(.628,.191),(.829,.177),(1.089,.056),(1.17,.087)],5,9)
for z in (1.077,1.522):
    lathe(-.646,0,[(z,.098),(z+.063,.103)],12,8)
for k in (0,pi):
    j=len(verts)
    for scale,m,d in ((1,8,.15),(.86,10,.18)):
        pts=[(0,-.41),(.228,-.187),(.281,.269),(0,.381),(-.281,.269),(-.228,-.187)]
        p=len(verts)
        loft([[(x*scale,y*scale,t) for x,y in pts] for t in (d-.064,d)],m)
        rotate(p,'X',pi/2,(0,0,1.484))
    emblem(0,-.187,1.495,.234,9)
    turn(j,k,.572,0)
quintain=finish('Quintain')

start()
for s in (-1,1):
    for t in (-1,1):
        j=len(verts)
        lathe(0,0,[(0,.078),(.145,.079)],8,6)
        lathe(0,0,[(.124,.067),(1.262,.061)],6,6)
        rotate(j,'X',-t*.289)
        rotate(j,'Y',-s*.215,(.334*s,-.333*t,.026))
block(0,0,.768,.698,.134,.116,7)
stand=finish('Target stand')
start()
for s in (-1,1):
    j=len(verts)
    for i,(r,m) in enumerate(((.64,7),(.601,12),(.459,10),(.365,13),(.265,10),(.168,13),(.093,10))):
        boss(0,-.033*i,1.307,r,m,.074 if i else .104,16 if r<.2 else 24)
    for i in range(8):
        a=i*pi/4
        tube([(.507*sin(a),-.131,1.307+.507*cos(a)),(.614*sin(a),-.118,1.307+.614*cos(a)),
              (.638*sin(a),0,1.307+.638*cos(a))],.032,13,5)
    turn(j,pi if s<0 else 0)
target=finish('Straw butt')

parts=(panel,light,low,pier,rack,plinth,axle,stand,dummy,quintain,target)
export = runpy.run_path(str(root/'tools/room_static.py'))['export']
export(out/'mesh/nexus-training.dat',b'KNTRAI01',[ob.name for ob in parts],384*1024)

start()
block(0,0,-.117,3,3,.117,0,0)
floor = finish('End grain',studio('blocks'))
rose = finish('Chalk yard',studio('circle'))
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
    place(panel if x else light,x,4.43)
    place(floor,x,3)
    place(rose,x,0)
place(plinth,-3,0)
place(axle,0,0)
place(stand,3,0)
place(dummy,-3,0)
place(quintain,0,0)
place(target,3,0)
place(rack,-2.81,3.6)
place(rack,3,3.6)
for x in (-4.42,4.42):
    place(pier,x,4.166)
for x,y,z,p,c in [(-3,-4,7,1420,(1,.761,.56)),(4,4,6,990,(.52,.71,1)),
                  (0,3.578,2.165,31,(1,.49,.16))]:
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
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Training.blend'))
bpy.ops.render.render(write_still=True)
