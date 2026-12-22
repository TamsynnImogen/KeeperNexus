"""The temple. One Blender unit is one navigable subtile."""
from pathlib import Path
from math import pi, sin, cos
from mathutils import Vector
import bpy
import random
import runpy

root = Path(__file__).resolve().parents[2]
out = root/'art/temple'
(out/'mesh').mkdir(parents=True,exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = 'CYCLES'
scene.cycles.samples = 12
scene.cycles.max_bounces = 3
scene.world = bpy.data.worlds.new('Sanctum')
scene.world.color = (.095,.119,.18)
rng = random.Random(9317)
studio = runpy.run_path(str(root/'tools/temple/materials.py'))['studio_material']
hardware = studio('sanctuary')
glow = hardware.copy()
glass = glow.node_tree.nodes.get('Principled BSDF')
glass.inputs['Emission Color'].default_value = (1,.25,.02,1)
glass.inputs['Emission Strength'].default_value = 2.1
geometry = runpy.run_path(str(root/'tools/room_geometry.py'),
    init_globals=dict(scene=scene,hardware=hardware,glow=glow,wall_names=('Temple wall','Low course','Altar wall')))
for key in ('verts','face','loft','block','turn','lathe','tube','finish','rotate','boss','emblem','start'):
    globals()[key] = geometry[key]

def trident(x,y,z,size):
    # Flared ivory tines with a central ridge running to each point.
    begin=len(verts)
    for s in (-1,1):
        profile=[(.157,.157,.0),(.157,.127,.12),(.172,.078,.48),
                 (.206,.071,.62),(.267,.054,.716),(.354,.009,.784)]
        loft([[(s*u+a*r,b*r,h) for a,b in ((0,-1.06),(1,0),(0,.81),(-1,0))]
              for u,r,h in profile],2,True,3)
    loft([[(a*r,b*r-.042,h) for a,b in ((0,-1),(1,0),(0,1),(-1,0))]
          for r,h in ((.139,.046),(.115,.14),(.065,.56),(.127,.75),(.011,1.))],3)
    for i in range(begin,len(verts)):
        a,b,c=verts[i]
        verts[i]=(x+a*size,y+b*size,z+c*size)

def crest(x,y,z,size):
    boss(x,y,z,size,8,.053,8)
    boss(x,y-.05,z,size*.83,0,.029,8)
    emblem(x,y-.084,z,size*.77,10)

def fluted(x,y,z,height,w):
    block(x,y,z,w,w*.76,height,2,.018)
    for s in (-1,0,1):
        block(x+s*w*.283,y-w*.382,z,w*.158,.047,height,3,min(.009,w*.032))

def shrine(fountain):
    start()
    block(0,.079,0,2.99,.231,3.96,0)
    for row in range(7):
        width=1.086-.23*max(row-3,0)
        for col in range(-3,4):
            x=col*.416
            block(x,-.077,.298+.47*row,.41,.201,.464,
                  rng.choice((4,4,5)) if abs(x)<width else rng.choice((0,1)),.018)
        if 3<=row<=5:
            for s in (-1,1):
                block(s*(width-.117),-.205,.683+.47*row,.351,.211,.119,2,.012)
        if row<=6:
            for s in (-1,1):
                block(s*width,-.207,.288+.47*row,.113,.2,.511,2,.012)
    for i in range(-2,3):
        block(i*.596,-.151,3.615,.591,.49,.36,1,.046)
        block(i*.596,-.157,0,.59,.488,.326,1,.037)
    for s in (-1,1):
        x=s*1.283
        fluted(x,-.204,.585,2.831,.317)
        for z in (.264,3.34):
            block(x,-.212,z,.411,.432,.274,0,.025)
            block(x,-.214,z+.234 if z<1 else z-.034,.418,.453,.085,9,.016)
            block(x,-.207,z-.044 if z<1 else z+.171,.429,.481,.1,1,.023)
        for z in (1.27,2.575):emblem(x,-.36,z,.122,9)
        if not fountain:
            continue
        # Brass spouts, streams and two rings of foam.
        x=s*.739
        boss(x,-.177,1.729,.153,8,.123,12)
        boss(x,-.273,1.729,.119,9,.107,12)
        tube([(x,-.363,1.729),(x,-.489,1.729),(x,-.547,1.684),
              (x,-.559,1.63)],.056,9,8)
        tube([(x,-.56,1.633),(x,-.571,1.553),(x,-.575,1.124),(x,-.58,.691)],.027,13,7)
        for r in (.063,.122):
            tube([(x+r*cos(i*pi/6),-.58+r*sin(i*pi/6)*.76,.722)
                  for i in range(12)],.011,13,4,True)
    if fountain:
        block(0,-.42,.103,2.123,.775,.548,4,.037)
        block(0,-.42,.133,2.157,.804,.082,8,.017)
        block(0,-.472,.624,2.153,.741,.086,9,.02)
        block(0,-.473,.698,1.975,.572,.024,12,.008)
        crest(0,-.807,.438,.211)
    crest(0,-.305,3.58,.333)
    trident(0,-.331,1.04 if fountain else 1.521,1.936 if fountain else 1.644)
    return finish('Temple wall' if fountain else 'Altar wall')

wall=shrine(True)
backing=shrine(False)


start()
for i in range(-2,3):
    block(i*.598,-.076,0,.59,.392,.794,4)
    block(i*.598,-.077,.765,.594,.407,.062,9,.009)
    block(i*.598,-.085,.817,.596,.453,.172,1)
crest(0,-.279,.414,.284)
low=finish('Low course')

start()
for z in (0,3.362):
    block(0,0,z,.941,.941,.348,1,.045)
    block(0,0,z+.335,.845,.845,.082,9,.013)
    block(0,0,z+.403,.777,.777,.215,4,.031)
block(0,0,.488,.618,.618,2.92,0)
for i in range(4):
    j=len(verts)
    fluted(0,-.253,.614,2.751,.443)
    for z in (.69,3.188):block(0,-.313,z,.578,.233,.138,9,.014)
    turn(j,i*pi/2)
pier=finish('Fluted pier')

start()
lathe(0,0,[(0,.488),(.163,.488),(.241,.422),(.594,.339),(.672,.392)],4,8)
for z,r in ((.055,.486),(.542,.391)):
    lathe(0,0,[(z,r),(z+.066,r),(z+.099,r-.036)],9,8)
for s in (-1,1):emblem(0,-.367*s,.36,.166,10)
lathe(0,0,[(.64,.399),(.759,.353)],2,8)
tube([(.421*cos(i*pi/16),.12,1.622+.421*sin(i*pi/16)) for i in range(32)],.043,9,7,True)
trident(0,0,.719,1.354)
statue=finish('Ivory votive')

start()
for i in range(2):
    lathe(0,0,[(i*.11,.492-i*.047),(.088+i*.11,.492-i*.047),(.118+i*.11,.46-i*.047)],2,8)
lathe(0,0,[(.212,.408),(.283,.371),(.706,.372),(.742,.435)],4,8)
for z,r in ((.235,.412),(.725,.47)):
    lathe(0,0,[(z,r),(z+.069,r),(z+.098,r-.026)],9,8)
for i in range(8):
    j=len(verts)
    if i%2:fluted(0,-.359,.318,.405,.139)
    else:emblem(0,-.346,.51,.124,10)
    turn(j,i*pi/4)
lathe(0,0,[(.818,.383),(.832,.372)],12,8)
font=finish('Lustration font')

start()
for x in (-.833,.833):
    block(x,0,0,.471,.83,.239,8)
    block(x,0,.237,.338,.638,.621,7)
    for s in (-1,1):
        block(x+s*.148,-.306,.224,.068,.131,.604,9,.012)
    block(x,0,.765,.421,.772,.164,9)
block(0,0,.831,2.493,.847,.198,7)
block(0,0,.874,2.561,.902,.093,9,.013)
block(0,0,1.007,2.507,.881,.079,8,.019)
crest(0,-.34,.794,.221)
for x in (-.808,0,.808):
    lathe(x,0,[(1.07,.154),(1.13,.123),(1.185,.223),(1.266,.29)],9,12)
    lathe(x,0,[(1.266,.266),(1.276,.25)],7,12)
lathe(0,0,[(1.267,.077),(1.406,.121),(1.542,.054),(1.654,.011)],14,8)
for i in range(6):
    a=pi*i/3
    x,y=.809+.158*cos(a),.158*sin(a)
    lathe(x,y,[(1.236,.051),(1.317,.118),(1.424,.083),(1.453,.032)],6,7)
    lathe(x,y,[(1.446,.019),(1.492,.033)],8,5)
    j=len(verts)
    loft([[(r+u,b,z) for u,b in ((0,-w),(.034,0),(0,w),(-.024,0))]
          for z,r,w in ((1.262,.028,.033),(1.37,.107,.112),(1.552,.241,.009))],3)
    turn(j,a,-.807,0)
lathe(.809,0,[(1.377,.073),(1.485,.137),(1.593,.069)],6,8)
lathe(-.807,0,[(1.33,.109),(1.47,.117),(1.597,.028)],11,8)
altar=finish('Offering table')

start()
lathe(.242,0,[(0,.246),(.181,.239),(.438,.162)],4,8)
lathe(.242,0,[(.395,.196),(.461,.19),(.531,.113)],9,8)
tube([(.242,0,.451),(.242,0,1.85),(.322,0,2.041),(.204,0,2.189),
      (-.096,0,2.189),(-.193,0,2.044),(-.167,0,1.971)],.052,9,7)
for i in range(3):
    a=2*pi*i/3
    tube([(-.17,0,2.),(-.17+.287*cos(a),.287*sin(a),1.293)],.015,8,5)
lathe(-.17,0,[(.956,.081),(1.087,.221),(1.274,.264),(1.429,.196),(1.561,.064)],8,12)
for z,r in ((1.219,.299),(1.463,.163)):
    lathe(-.17,0,[(z,r),(z+.057,r)],9,12)
for i in range(8):
    j=len(verts)
    boss(0,-.225,1.153,.046,14,.03,6)
    boss(0,-.204,1.374,.044,15,.034,6)
    turn(j,i*pi/4,-.17,0)
censer=finish('Hanging censer')

parts=(wall,low,pier,statue,font,altar,censer,backing)
export=runpy.run_path(str(root/'tools/room_static.py'))['export']
export(out/'mesh/nexus-temple.dat',b'KNTEMP01',[ob.name for ob in parts],384*1024)
start()
block(0,0,-.12,3,3,.12,0,0)
tiles=[finish(name,studio(name)) for name in ('malachite','marble','pool')]
for ob in (*parts,*tiles):
    ob.hide_render=True
    ob.hide_set(True)

def place(ob,x,y,z=0,a=0):
    obj=ob.copy()
    scene.collection.objects.link(obj)
    obj.hide_render=False
    obj.hide_set(False)
    obj.location=(x,y,z)
    obj.rotation_euler.z=a

for x in (-3,0,3):
    place(wall if x else backing,x,4.43)
    place(tiles[0],x,3)
    place(tiles[1 if not x else 0],x,0)
place(altar,0,2.36)
place(censer,2.72,.078)
place(statue,-3.3,.24)
place(font,-1.77,-.772)
for s in (-1,1):place(pier,s*4.42,4.453)
for x,y,z,p,c in [(-3,-4,7,1420,(1,.761,.56)),(4,4,6,990,(.52,.71,1)),
                  (2.2,.1,1.42,5,(.1,.86,.7)),(-2.2,.1,1.42,5,(.1,.86,.7)),(0,2.04,1.11,9,(1,.44,.08))]:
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
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Temple.blend'))
bpy.ops.render.render(write_still=True)
