"""Wooden and stone bridge kits. One Blender unit is one subtile; a slab spans three.

The walking surface is z=0. Blender +y is map north. Part order matches
shape_edges in queue_bridge_slab: interior, west edge, north-west corner,
west and east edges, dead end open to the east, and an isolated slab.
"""
from pathlib import Path
from math import pi, sin, cos
from mathutils import Vector
import bpy
import runpy

root = Path(__file__).resolve().parents[2]
out = root/'art/bridges'
(out/'mesh').mkdir(parents=True,exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = 'CYCLES'
scene.cycles.samples = 12
scene.cycles.max_bounces = 3
scene.world = bpy.data.worlds.new('Crossing')
scene.world.color = (.095,.119,.18)
# tools/bridges/build.sh writes the maps and PhotoCraft finishes the base colour first.
studio = runpy.run_path(str(root/'tools/room_pbr.py'),init_globals={'room':'bridges','seed':5150})['studio_material']
hardware = studio('fittings')
glow = hardware.copy()
lamp = glow.node_tree.nodes.get('Principled BSDF')
lamp.inputs['Emission Color'].default_value = (1,.55,.15,1)
lamp.inputs['Emission Strength'].default_value = 4
geometry = runpy.run_path(str(root/'tools/room_geometry.py'),
    init_globals=dict(scene=scene,hardware=hardware,glow=glow,wall_names=()))
for key in ('verts','face','loft','block','turn','lathe','tube','finish','rotate','boss','emblem','start'):
    globals()[key] = geometry[key]

# Atlas slots: basalt 0 and 1, pale stone 2, black iron 3, oak 4, weathered
# oak 5, hemp 6, rusted strap 7, steel 8, brass 9, owner colour 10, forged
# iron 11, orange enamel 12, ember 13, lamp glass 14 and soot 15.
EDGES = (0, 4, 5, 12, 7, 15)
SIDES = {1: pi, 2: 0., 4: -pi/2, 8: pi/2}   # Turn a south-side fitting onto each edge.

def plate(x,y,z,outline,depth,m):
    loft([[(x+u,y-t,z+v) for u,v in outline] for t in (0,depth)],m)

def placed(build,angle,*args):
    j=len(verts)
    build(*args)
    turn(j,angle)

def hoop(x,y,z,r,m=6,n=7):
    # A rope lashing wound round a horizontal member running along x.
    tube([(x,y+r*cos(2*pi*k/n),z+r*sin(2*pi*k/n)) for k in range(n)],.028,m,4,True)

def lantern(x,y,z,s=1.):
    block(x,y+.07*s,z+.02,.05,.14,.05,3,0)
    lathe(x,y,[(z-.12*s,.055*s),(z-.1*s,.075*s),(z+.07*s,.075*s),(z+.09*s,.05*s)],14,6)
    lathe(x,y,[(z+.08*s,.09*s),(z+.12*s,.09*s),(z+.18*s,.02*s)],3,6)
    lathe(x,y,[(z-.15*s,.08*s),(z-.11*s,.08*s)],3,6)

def wood_rail():
    """Low parapet on the south edge: X braces lashed between basalt anchor piers."""
    y=-1.33
    # One pier per edge at its east end, so a straight run alternates pier and rail.
    px=1.2
    block(px,y,-.62,.42,.42,1.52,0,.04)
    block(px,y,.9,.5,.5,.16,1,.05)
    for z in (-.3,.35):
        block(px,y,z,.44,.44,.04,1,.012)
    emblem(px,y-.215,.55,.08,10)
    j=len(verts)
    emblem(0,0,0,.08,10)
    turn(j,pi,px,y+.215)
    for k in range(j,len(verts)):
        a,b,c=verts[k]
        verts[k]=(a,b,c+.55)
    lantern(px,y-.3,.68)
    lantern(px,y+.3,.68)
    block(px,y-.215,.08,.06,.02,.16,9,.006)
    x0,x1=-1.5,px-.21
    block((x0+x1)/2,y,.78,x1-x0,.13,.13,4,.025)
    block((x0+x1)/2,y,.08,x1-x0,.13,.12,4,.025)
    for x in (x0+.07,):
        block(x,y,.08,.13,.13,.83,5,.02)
    for a,b in (((x0+.1,.18),(x1-.08,.74)),((x0+.1,.74),(x1-.08,.18))):
        tube([(a[0],y,a[1]),(b[0],y,b[1])],.055,5,4)
    mid=(x0+x1)/2
    plate(mid,y-.075,.46,[(-.07,0),(0,-.07),(.07,0),(0,.07)],.03,9)
    for x in (x0+.32,x1-.32):
        for z in (.78,.14):
            hoop(x,y,z+.06,.1)
    # Fascia and trestle legs below the deck.
    block(0,y-.08,-.36,3.,.16,.32,5,.03)
    for x in (-.62,):
        for s in (-1,1):
            tube([(x+s*.05,y-.02,-.32),(x+s*.36,y-.2,-1.0)],.06,4,4)
        block(x,y-.02,-.42,.58,.14,.1,4,.02)
        for s in (-1,1):
            block(x+s*.37,y-.2,-1.05,.18,.18,.12,11,.02)

def wood_bollard(x,y):
    block(x,y,-.7,.4,.4,.55,0,.04)
    lathe(x,y,[(-.18,.2),(.5,.17),(.56,.2),(.64,.2),(.7,.15)],4,8)
    for z in (.05,.45):
        lathe(x,y,[(z,.215),(z+.05,.215)],11,8)
    emblem(x,y-.2,.28,.06,10)
    for k in range(3):
        tube([(x+.27*cos(a),y+.27*sin(a),-.1+.06*k+.03*sin(3*a)) for a in [i*pi/6 for i in range(12)]],.045,6,5,True)

def wood_winch():
    # Mooring winch: two cheeks, a rope spool on an iron axle and a crank.
    for s in (-1,1):
        x=s*.42
        block(x,0,0,.1,.7,.12,4,.02)
        loft([[(x-.05,-.32,.1),(x+.05,-.32,.1),(x+.05,.32,.1),(x-.05,.32,.1)],
              [(x-.05,-.12,.68),(x+.05,-.12,.68),(x+.05,.12,.68),(x-.05,.12,.68)]],4)
        boss(x+s*.06,0,.55,.12,11,.04,8)
        j=len(verts); boss(0,0,0,.12,11,.04,8); rotate(j,'Z',s*pi/2,(x+s*.06,0,.55))
    j=len(verts)
    lathe(0,0,[(-.34,.21),(.34,.21)],6,10)
    rotate(j,'Y',pi/2,(0,0,.55))
    j=len(verts)
    lathe(0,0,[(-.37,.24),(-.33,.24)],11,10); lathe(0,0,[(.33,.24),(.37,.24)],11,10)
    rotate(j,'Y',pi/2,(0,0,.55))
    tube([(.47,0,.55),(.62,0,.55),(.62,0,.32),(.78,0,.32)],.035,11,5)
    j=len(verts); lathe(0,0,[(0,.05),(.24,.05)],5,6); rotate(j,'Y',pi/2,(.75,0,.32))
    emblem(-.42,-.36,.3,.07,10)

def stone_rail():
    """Low crenellated basalt parapet with iron straps and glowing vents."""
    y=-1.31
    block(0,y,-.2,3.,.38,.82,0,.04)
    block(0,y,.58,3.,.44,.12,1,.04)
    for x in (-1.,0.,1.):
        block(x,y,.68,.56,.44,.3,1,.05)
    for x in (-1.36,1.36):
        block(x,y,-.2,.12,.46,1.08,7,.02)
        for z in (.05,.55):
            boss(x,y-.235,z,.03,11,.02,4)
    block(0,y-.2,.32,2.6,.05,.1,7,.015)
    for x in (-.8,.8):
        boss(x,y-.23,.37,.028,11,.018,4)
    plate(0,y-.225,.37,[(-.12,0),(0,-.1),(.12,0),(0,.1)],.03,12)
    emblem(0,y-.257,.37,.065,10)
    # Cooling vents on the outer face show the heat beneath.
    for x in (-.55,.55):
        for i in range(3):
            a=pi*i/2
            block(x+.17*cos(a),y-.19,.03+.15*sin(a),.1,.04,.08,1,0)
        block(x,y-.17,-.02,.3,.02,.14,13,0)
        for k in (-1,0,1):
            block(x+.075*k,y-.2,-.02,.022,.03,.14,11,0)
    for x in (-.25,.25):
        plate(x,y-.19,.08,[(-.05,-.03),(0,-.008),(.05,-.03),(.05,.03),(0,.008),(-.05,.03)],.025,9)
    # Segmental arch springing from flared feet, below the deck edge.
    block(0,y,-.42,3.,.34,.24,1,.03)
    for s in (-1,1):
        loft([[(s*1.2+a,y+b,z) for a,b in ((-.22,-.2),(.22,-.2),(.22,.2),(-.22,.2))] for z in (-1.05,-.42)],0)
        block(s*1.2,y,-1.08,.6,.52,.12,1,.03)
    for i in range(9):
        a0,a1=pi*i/9,pi*(i+1)/9
        loft([[(r*cos(a),y+t,-1.04+.62*r*sin(a)/.98) for r,a in ((.98,a0),(.98,a1),(1.22,a1),(1.22,a0))] for t in (-.19,.19)],1 if i%2 else 0)

def ember_beacon(x,y,z=0.,s=1.):
    lathe(x,y,[(z,.26*s),(z+.12*s,.26*s),(z+.18*s,.17*s),(z+.3*s,.15*s)],0,8)
    lathe(x,y,[(z+.3*s,.08*s),(z+.38*s,.12*s),(z+.58*s,.12*s),(z+.66*s,.06*s)],13,6)
    for k in range(6):
        a=k*pi/3
        tube([(x+.16*s*cos(a),y+.16*s*sin(a),z+.3*s),(x+.2*s*cos(a),y+.2*s*sin(a),z+.5*s),
              (x+.13*s*cos(a),y+.13*s*sin(a),z+.72*s),(x+.17*s*cos(a),y+.17*s*sin(a),z+.86*s)],.025*s,11,4)
    for zz in (.3,.6):
        lathe(x,y,[(z+zz*s,.2*s),(z+(zz+.04)*s,.2*s)],11,8)

def cutwater(x,y):
    # Iron-clad pier with its point toward the current.
    loft([[(x+a,y+b,z) for a,b in ((-.3,-.3),(.35,-.3),(.62,0),(.35,.3),(-.3,.3))] for z in (-1.05,-.1)],0)
    loft([[(x+a,y+b,-.1) for a,b in ((-.3,-.3),(.35,-.3),(.62,0),(.35,.3),(-.3,.3))],
          [(x+a,y+b,.32) for a,b in ((-.22,-.22),(.25,-.22),(.36,0),(.25,.22),(-.22,.22))]],1)
    tube([(x+.62,y,-1.0),(x+.62,y,-.1),(x+.36,y,.32)],.05,11,4)
    emblem(x+.1,y-.31,-.35,.08,10)

def deck(stone):
    start()
    if stone:
        loft([[(a*1.5,b*1.5,-.24) for a,b in ((-1,-1),(1,-1),(1,1),(-1,1))],
              [(a*1.5,b*1.5,0) for a,b in ((-1,-1),(1,-1),(1,1),(-1,1))]],0)
    else:
        loft([[(a*1.5,b*1.5,-.18) for a,b in ((-1,-1),(1,-1),(1,1),(-1,1))],
              [(a*1.5,b*1.5,0) for a,b in ((-1,-1),(1,-1),(1,1),(-1,1))]],0)
    return finish('Stone deck' if stone else 'Oak deck',studio('voussoir' if stone else 'planks'))

def piece(stone,edges,name):
    start()
    rail=stone_rail if stone else wood_rail
    for bit,angle in SIDES.items():
        if edges & bit:
            placed(rail,angle)
    if edges == 7:
        # The dead end faces west over the liquid.
        if stone: cutwater(-1.85,0)
        else: wood_bollard(-1.85,0)
    if edges == 15:
        if stone: ember_beacon(0,0)
        else: wood_winch()
    if edges == 0:
        # Junction posts sit under the deck corners and keep the walkway clear.
        for s in (-1,1):
            for t in (-1,1):
                if stone:
                    block(s*1.3,t*1.3,-1.05,.36,.36,.82,0,.04)
                else:
                    block(s*1.3,t*1.3,-1.05,.2,.2,.86,4,.02)
    return finish(name)

names=('Interior','West edge','North-west corner','Crossing','Dead end','Isolated')
parts=[piece(False,e,'Oak '+n.lower()) for e,n in zip(EDGES,names)]
parts+=[piece(True,e,'Basalt '+n.lower()) for e,n in zip(EDGES,names)]
decks=[deck(False),deck(True)]
import bmesh
for ob in (*parts,*decks):
    # Lofts and lathes mix windings. Face outwards for the exported lighting.
    bm=bmesh.new(); bm.from_mesh(ob.data)
    bmesh.ops.recalc_face_normals(bm,faces=bm.faces)
    bm.to_mesh(ob.data); bm.free()
export=runpy.run_path(str(root/'tools/room_static.py'))['export']
export(out/'mesh/nexus-bridges.dat',b'KNBRDG01',[ob.name for ob in (*parts,*decks)],768*1024)
for ob in (*parts,*decks):
    ob.hide_render=True
    ob.hide_set(True)

def place(ob,x,y,a=0):
    obj=ob.copy()
    scene.collection.objects.link(obj)
    obj.hide_render=False
    obj.hide_set(False)
    obj.location=(x,y,0)
    obj.rotation_euler.z=a

# A short wooden crossing on the left and a stone causeway on the right.
for y,shape in ((3,3),(0,0),(-3,3)):
    place(decks[0],-3.6,y); place(parts[shape],-3.6,y)
place(decks[0],-6.6,0); place(parts[4],-6.6,0)
for y,shape in ((3,3),(0,3),(-3,4)):
    place(decks[1],3.6,y); place(parts[6+shape],3.6,y,-pi/2 if shape==4 else 0)
place(decks[1],7.2,3); place(parts[11],7.2,3)
for x,y,z,p,c in [(-3,-4,7,1500,(1,.79,.6)),(4,4,6,990,(.52,.68,1)),(3.6,-1.5,-1.2,300,(1,.4,.1))]:
    data=bpy.data.lights.new('Lamp','AREA')
    data.energy=p
    data.color=c
    data.size=5
    ob=bpy.data.objects.new('Lamp',data)
    scene.collection.objects.link(ob)
    ob.location=(x,y,z)
    ob.rotation_euler=(Vector((0,0,0))-ob.location).to_track_quat('-Z','Y').to_euler()
cam=bpy.data.objects.new('Camera',bpy.data.cameras.new('Ortho'))
scene.collection.objects.link(cam)
scene.camera=cam
cam.data.type='ORTHO'
cam.location=(5,-16,11)
cam.rotation_euler=(Vector((0,0,-.3))-cam.location).to_track_quat('-Z','Y').to_euler()
cam.data.ortho_scale=17.5
scene.render.resolution_percentage=100
scene.render.resolution_x=1440
scene.render.resolution_y=1080
scene.render.filepath='//studio.png'
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Bridges.blend'))
bpy.ops.render.render(write_still=True)
