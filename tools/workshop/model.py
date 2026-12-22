"""The workshop. One Blender unit is one navigable subtile."""
from pathlib import Path
from math import pi, sin, cos
from mathutils import Vector
import bpy
import random
import runpy

root = Path(__file__).resolve().parents[2]
out = root/'art/workshop'
(out/'mesh').mkdir(parents=True,exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = 'CYCLES'
scene.cycles.samples = 12
scene.cycles.max_bounces = 3
scene.world = bpy.data.worlds.new('Vesper')
scene.world.color = (.095,.119,.18)
rng = random.Random(2801)
studio = runpy.run_path(str(root/'tools/workshop/materials.py'))['studio_material']
hardware = studio('smithy')
glow = hardware.copy()
glass = glow.node_tree.nodes.get('Principled BSDF')
glass.inputs['Emission Color'].default_value = (1,.33,.06,1)
glass.inputs['Emission Strength'].default_value = 5
geometry = runpy.run_path(str(root/'tools/room_geometry.py'),
    init_globals=dict(scene=scene,hardware=hardware,glow=glow,wall_names=('Firebox','Tool bay','Low course')))
for key in ('verts','face','loft','block','turn','lathe','tube','finish','rotate','boss','emblem','start'):
    globals()[key] = geometry[key]

def pin(x,y,z,r=.042):
    boss(x,y,z,r,11,.031,6)

def gear(x,y,z,r,teeth=10,m=9):
    j=len(verts)
    outline=[]
    for i in range(teeth):
        for f,q in ((0,.78),(.16,1),(.61,1),(.72,.78)):
            a=2*pi*(i+f)/teeth
            outline.append((r*q*cos(a),r*q*sin(a)))
    loft([[(u,v,w) for u,v in outline] for w in (0,.061)],m)
    rotate(j,'X',pi/2,(x,y,z))
    boss(x,y-.059,z,r*.679,8,.018,12)
    for i in range(3):
        a=i*pi/3
        tube([(x+s*r*.628*sin(a),y-.076,z+s*r*.628*cos(a)) for s in (-1,1)],r*.071,m,5)
    boss(x,y-.078,z,r*.279,m,.066)

def wall(fire):
    start()
    block(0,.064,0,2.99,.224,3.951,3)
    for row in range(7):
        n=4+row%2
        w=2.36/n
        for i in range(n):
            block((i-(n-1)*.5)*w,-.08,.359+row*.444,w-.01,.189,.435,rng.choice([0,0,1,4]),.029)
    for x in (-1.311,1.311):
        for k in range(3):
            block(x,-.133,.323+k*1.065,.369,.491,1.06,k%2,.042)
        block(x,-.153,.016,.375,.65,.364,1)
        for z in (.817,3.1):
            block(x,-.159,z,.375,.547,.194,8,.015)
            pin(x,-.438,z+.085,.061)
        emblem(x,-.393,2.241,.208,10)
    for i in range(-2,3):
        block(i*.597,-.183,3.536,.59,.568,.457,1,.046)
        block(i*.464,-.169,0,.457,.632,.361,0)
    # Shared copper header, flange bands and a central takeoff.
    tube([(-1.185,-.301,3.068),(1.185,-.301,3.068)],.139,12,8)
    for x in (-.877,0,.877):
        tube([(x-.079,-.301,3.068),(x+.079,-.301,3.068)],.186,8,8)
        pin(x,-.475,3.068)
    if fire:
        tube([(0,-.321,3.07),(0,-.416,2.944),(0,-.416,2.64)],.157,12,8)
        lathe(0,-.4,[(2.218,.342),(2.637,.254),(2.722,.256)],8,8)
        lathe(0,-.4,[(2.556,.3),(2.659,.303)],9,8)
        # Recessed ember bed and rounded, riveted arch.
        block(0,-.247,.498,1.932,.171,1.397,3)
        for i in range(-3,4):
            for k in range(3):
                block(.254*i,-.338,.627+k*.373,.243,.089,.355,14,.018)
            block(.254*i,-.331,1.742,.243,.088,.462-.031*i*i,14,.018)
        for i in range(-3,3):
            block(.254*(i+.5),-.429,.506,.055,.092,1.717-.028*(i+.5)**2,8,.009)
        for i in range(4):
            block(0,-.423,.556+i*.38,1.83,.116,.073,8,.011)
        for s in (-1,1):
            block(s*.953,-.419,.402,.214,.278,1.431,8)
            for k in range(3):
                pin(s*.953,-.562,.656+k*.48,.057)
        for i in range(9):
            j=len(verts)
            a,b=(i/9-.5)*pi,((i+1)/9-.5)*pi
            shape=[(r*sin(t),1.778+.496*r*cos(t)) for r,t in
                   ((.84,a),(.84,b),(1.07,b),(1.07,a))]
            loft([[(x,z,d) for x,z in shape] for d in (.297,.561)],8 if i!=4 else 12)
            rotate(j,'X',pi/2)
            if i%2==0:
                a=((i+.5)/9-.5)*pi
                pin(.955*sin(a),-.571,1.778+.468*cos(a))
        block(0,-.395,.371,2.103,.55,.267,8)
        for i in range(-2,3):pin(i*.409,-.675,.502,.071)
    else:
        # An oak bench recessed below a tool board and two meshed spur wheels.
        for i in range(6):block(0,-.245,1.1+.286*i,2.105,.156,.279,6 if i%2 else 7,.019)
        for x in (-.994,.994):
            block(x,-.279,.995,.101,.186,1.947,8,.009)
            for z in (1.35,2.64):pin(x,-.379,z)
        for x in (-.876,.876):
            block(x,-.562,.039,.218,.31,1.029,7)
            block(x,-.56,.039,.255,.343,.25,8)
        for i in range(3):block(0,-.281-i*.224,.94,2.172,.221,.158,6,.013)
        block(0,-.772,.816,2.108,.127,.179,8,.016)
        for x in (-.944,-.317,.317,.944):pin(x,-.845,.899)
        emblem(0,-.849,.89,.128,10)
        for x in (-.744,-.477):
            for s in (-1,1):
                tube([(x-.082*s,-.417,1.716),(x-.049*s,-.417,2.034),(x+.063*s,-.417,2.288),
                      (x+.085*s,-.417,2.391),(x+.044*s,-.417,2.451)],.031,11)
            pin(x,-.453,2.168)
        for x in (-.137,.154):
            block(x,-.394,1.704,.062,.077,.581,6,.012)
            block(x,-.402,2.269,.24,.146,.141,11,.012)
        gear(.576,-.381,2.312,.355,12)
        gear(.732,-.381,1.824,.213,9,12)
        block(.53,-.582,1.076,.405,.409,.203,8,.024)
        for x in (.399,.662):block(x,-.589,1.225,.101,.447,.18,11,.017)
        boss(.525,-.805,1.183,.084,12,.08)
        tube([(.523,-.888,.992),(.523,-.888,1.356)],.024,11)
        for i in (0,1):lathe(-.479,-.583,[(1.09+i*.109,.202),(1.201+i*.109,.188)],8,10)
    return finish('Firebox' if fire else 'Tool bay')

firebox=wall(True)
tools=wall(False)
start()
for i in range(-2,3):
    block(i*.597,-.026,0,.589,.313,.797,i%2)
    block(i*.597,-.098,.788,.589,.373,.202,1)
tube([(-1.495,-.214,.466),(1.495,-.214,.466)],.096,12)
for i in (-1,1):
    pin(i*.842,-.312,.47,.093)
low=finish('Low course')
start()
for i in range(4):
    block(0,0,i,.71-.034*i,.71-.034*i,.99,i%2,.041)
for z in (0,3.581):block(0,0,z,.86,.86,.419,1,.043)
for z in (.88,3.244):block(0,0,z,.754,.754,.179,8,.019)
for i in range(4):
    j=len(verts)
    emblem(0,-.338,2.22,.291,10)
    for z in (.959,3.327):
        for x in (-.229,.229):pin(x,-.381,z,.06)
    turn(j,i*pi/2)
pier=finish('Banded pier')

# Forged steel on a banded tree stump. Keep the horn inside the work cell.
start()
lathe(-.051,0,[(.008,.413),(.165,.407),(.681,.348)],7,12)
for i in range(12):
    j=len(verts)
    block(.35,0,.054,.092,.193,.621,6 if i%3 else 7,.016)
    turn(j,i*pi/6,-.051)
for z,r in ((.035,.43),(.556,.413)):
    lathe(-.051,0,[(z,r),(z+.103,r)],8,12)
for i in range(10):
    j=len(verts)
    pin(0,-.422,.087,.034)
    turn(j,i*pi/5,-.051)
block(-.085,0,.67,.636,.426,.111,8,.024)
loft([[(-.089+u*w,v*d,z) for u,v in [(-1,-1),(1,-1),(1,1),(-1,1)]]
      for z,w,d in [(.747,.265,.187),(.88,.153,.123),(.992,.163,.142),(1.155,.332,.183)]],8)
block(-.09,0,1.117,.708,.389,.188,11,.02)
block(-.278,0,1.306,.076,.074,.009,3,0)
j=len(verts)
lathe(0,0,[(0,.128),(.108,.106),(.24,.021)],11,8)
rotate(j,'Y',pi/2,(.235,0,1.193))
emblem(-.091,-.198,1.159,.149,10)
tube([(.292,-.316,.182),(.141,-.178,1.063)],.043,6)
block(.266,-.351,.115,.349,.163,.171,11,.012)
block(.269,-.355,.111,.083,.185,.184,9,.009)
anvil=finish('Horn anvil')

start()
# The bellows occupy the right third of the forge.
lathe(-.113,0,[(.009,.391),(.195,.381),(.904,.331)],0,10)
for z,r in ((.022,.398),(.758,.365)):
    lathe(-.113,0,[(z,r),(z+.118,r)],8,10)
for s in (-1,1):
    block(-.113+s*.264,-.198,0,.142,.223,.786,1,.021)
    pin(-.113+s*.264,-.313,.696)
lathe(-.113,0,[(.873,.36),(.994,.366),(1.32,.178),(1.394,.148)],9,10)
# A hollow chimney lip and a recessed dark interior avoid depth flicker.
loft([[(-.113+r*cos(i*pi/5),r*sin(i*pi/5),z) for i in range(10)]
      for z,r in ((1.379,.176),(1.509,.181),(1.524,.164),(1.524,.129),(1.401,.129))],12,False)
lathe(-.113,0,[(1.395,.137),(1.401,.136)],3,10)
block(-.113,-.287, .946,.212,.112,.264,8,.012)
emblem(-.113,-.344,1.072,.125,10)
boss(-.113,-.311,.464,.233,8,.071,12)
boss(-.113,-.385,.46,.173,14,.022,12)
block(-.113,-.342,.017,.509,.206,.277,1)
for i in range(5):
    lathe(-.269+.078*i,-.41,[(.286,.051),(.336+.019*(i%2),.029)],14,6)
tube([(-.119,.141,1.331),(-.119,.296,1.331),(.24,.296,1.331),(.326,.286,1.225),(.326,.286,.608)],.051,12)
for i in range(6):
    block(.343,.039,.331+.096*i,.241,.377,.091,13 if i%2 else 7,.016)
for z in (.203,.912):block(.342,.039,z,.276,.419,.129,8,.018)
tube([(.248,-.043,1.049),(.425,-.043,1.273),(.425,-.298,1.3)],.032,11)
furnace=finish('Bellows forge')

def box(door):
    start()
    block(0,0,.069,.736,.696,.145,7)
    for i in range(4):
        j=len(verts)
        for k in range(-2,3):
            block(k*.142,-.363,.096,.138,.083,.563,6 if k%3 else 7,.012)
        for z in (.038,.584):block(0,-.382,z,.854,.095,.122,7,.014)
        for x in (-.355,.355):
            block(x,-.377,.032,.147,.139,.689,8,.012)
            for z in (.104,.639):pin(x,-.446,z,.043)
        block(0,-.411,.222,.249,.044,.261,8,.012)
        emblem(0,-.437,.354,.119,10)
        turn(j,i*pi/2)
    if door:
        for k in range(-2,3):
            block(k*.132,0,.667,.128,.687,.094,6 if k%2 else 7,.011)
        for x in (-.205,.205):
            block(x,0,.756,.084,.707,.041,8,.008)
            for y in (-.257,.257):lathe(x,y,[(.791,.028),(.824,.024)],9,6)
        block(0,0,.769,.213,.15,.059,9,.012)
    else:
        block(0,0,.162,.658,.654,.307,15)
        gear(-.134,.273,.62,.214,10,11)
        gear(.117,.029,.657,.163,9,9)
        gear(-.138,-.129,.566,.128,8,8)
        tube([(.25,-.311,.631),(.25,.211,.812)],.055,11)
    return finish('Door hardware' if door else 'Trap components')
gears=box(False)
boards=box(True)
parts=(firebox,tools,low,pier,anvil,furnace,gears,boards)
export=runpy.run_path(str(root/'tools/room_static.py'))['export']
export(out/'mesh/nexus-workshop.dat',b'KNWORK01',[ob.name for ob in parts],384*1024)
start()
block(0,0,-.117,3,3,.117,0,0)
floor=finish('Flagstone',studio('flags'))
vent=finish('Flue',studio('vent'))
for ob in (*parts,floor,vent):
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
    place(firebox if x else tools,x,4.43)
    place(vent if x else floor,x,3)
    place(floor,x,0)
for x in (-4.425,4.425):place(pier,x,4.3)
place(anvil,-1.46,.169)
place(furnace,.265,.72)
place(boards,2.17,.43,0,-.138)
place(gears,3.106,.047,0,.082)
for x,y,z,p,c in [(-3,-4,7,1420,(1,.761,.56)),(4,4,6,990,(.52,.71,1)),
                  (3.0,3.2,1.2,41,(1,.324,.072)),(-3.0,3.2,1.2,41,(1,.324,.072)),(0,-.12,.52,4,(1,.49,.16))]:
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
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Workshop.blend'))
bpy.ops.render.render(write_still=True)
