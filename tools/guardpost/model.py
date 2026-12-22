"""The watch station. One Blender unit is one navigable subtile.

Every piece faces -Y (south). The engine turns the bell and the rack so they
back onto the edge of the post and face inward.
"""
from pathlib import Path
from math import pi, sin, cos
from mathutils import Vector
import bpy
import runpy

root = Path(__file__).resolve().parents[2]
out = root/'art/guardpost'
(out/'mesh').mkdir(parents=True,exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = 'CYCLES'
scene.cycles.samples = 12
scene.cycles.max_bounces = 3
scene.world = bpy.data.worlds.new('Watch')
scene.world.color = (.095,.119,.18)
# tools/guardpost/build.sh writes the maps and PhotoCraft finishes the base colour first.
studio = runpy.run_path(str(root/'tools/room_pbr.py'),init_globals={'room':'guardpost','seed':6160})['studio_material']
hardware = studio('watch')
glow = hardware.copy()
lamp = glow.node_tree.nodes.get('Principled BSDF')
lamp.inputs['Emission Color'].default_value = (1,.55,.15,1)
lamp.inputs['Emission Strength'].default_value = 5
geometry = runpy.run_path(str(root/'tools/room_geometry.py'),
    init_globals=dict(scene=scene,hardware=hardware,glow=glow,wall_names=()))
for key in ('verts','face','loft','block','turn','lathe','tube','finish','rotate','boss','emblem','start'):
    globals()[key] = geometry[key]

# Atlas slots: slate 0 and 1, pale stone 2, black iron 3, dark oak 4,
# weathered oak 5, hemp 6, teal cloth 7, steel 8, brass 9, owner colour 10,
# forged iron 11, bell bronze 12, ember 13, flame 14 and white linen 15.

def plate(x,y,z,outline,depth,m,scale=1.):
    """Extrude an anticlockwise outline in the XZ plane towards -Y."""
    loft([[(x+u*scale,y-t,z+v*scale) for u,v in outline] for t in (0,depth)],m)

def bowtie(x,y,z,r,m=9):
    plate(x,y,z,[(-r,-.62*r),(0,-.2*r),(r,-.62*r),(r,.62*r),(0,.2*r),(-r,.62*r)],.025,m)

def diamond(x,y,z,r,m=9):
    plate(x,y,z,[(0,-1.35*r),(r,0),(0,1.35*r),(-r,0)],.03,m)
    plate(x,y-.03,z,[(0,-.8*r),(.5*r,0),(0,.8*r),(-.5*r,0)],.015,8 if m==9 else 9)

ALMOND=[(-1,0),(-.6,-.34),(0,-.5),(.6,-.34),(1,0),(.6,.34),(0,.5),(-.6,.34)]
def eye(x,y,z,r,back=False):
    """A white almond eye with a dark pupil, facing -Y (or +Y when back)."""
    j=len(verts)
    plate(0,0,0,[(u*r,v*r) for u,v in ALMOND],.012,15)
    plate(0,-.012,0,[(.42*r*cos(k*pi/4),.42*r*sin(k*pi/4)) for k in range(8)],.01,3)
    if back:
        turn(j,pi)
    for k in range(j,len(verts)):
        u,v,w=verts[k]
        verts[k]=(x+u,y+v,z+w)

# A swallowtail pennant hanging from its top edge.
PENNANT=[(-.22,0),(-.22,-.9),(0,-.68),(.22,-.9),(.22,0)]
def pennant(x,y,z,s=1.):
    plate(x,y+.015,z,[(u*1.12,v*1.04+.01) for u,v in PENNANT],.03,10,s)
    plate(x,y,z,PENNANT,.03,7,s)
    plate(x,y+.032,z,PENNANT,.02,7,s)
    eye(x,y-.031,z-.36*s,.15*s)
    eye(x,y+.053,z-.36*s,.15*s,back=True)
    tube([(x-.29*s,y+.0,z+.02),(x+.29*s,y+.0,z+.02)],.024*s,11,6)
    for t in (-1,1):
        lathe(0,0,[(0,.035*s),(.05*s,.035*s)],11,6)
        j=len(verts)-12
        rotate(j,'Y',pi/2,(x+t*.31*s,y,z+.02))

def pole(x,y,top,s=1.,arm=True):
    lathe(x,y,[(0,.045*s),(top,.036*s)],4,8)
    for z in (.32*s,top-.42*s):
        lathe(x,y,[(z,.05*s),(z+.06*s,.05*s)],3,8)
    lathe(x,y,[(top,.05*s),(top+.05*s,.06*s),(top+.2*s,.012)],9,4)
    if arm:
        # The pennant hangs from an arm that reaches off the pole.
        tube([(x,y,top-.12*s),(x+.42*s,y,top-.12*s)],.03*s,4,6)
        lathe(x+.44*s,y,[(top-.17*s,.035*s),(top-.07*s,.035*s),(top,.012)],9,4)
        tube([(x+.02,y,top-.36*s),(x+.24*s,y,top-.14*s)],.02*s,11,4)
        pennant(x+.24*s,y,top-.19*s,s)

def pennant_post():
    start()
    lathe(0,0,[(0,.22),(.09,.22),(.13,.17),(.17,.15)],0,8)
    lathe(0,0,[(.15,.12),(.19,.12)],3,8)
    for i in range(4):
        j=len(verts)
        bowtie(0,-.2,.05,.045)
        turn(j,i*pi/2)
    pole(0,0,2.3)
    return finish('Pennant post')

def platform():
    """Raised watch platform on a stone base, with a one-sided timber breastwork."""
    start()
    block(0,.06,0,1.16,1.08,.36,0,.04)
    block(0,.06,.36,1.22,1.14,.07,1,.03)
    block(0,-.58,0,.8,.22,.24,1,.03)
    block(0,-.78,0,.8,.2,.12,1,.03)
    diamond(0,-.484,.19,.07,8)
    for s in (-1,1):
        bowtie(s*.45,-.484,.06,.05)
    # Plank deck.
    for i in range(6):
        block(0,-.42+.18*i,.43,1.08,.16,.035,4 if i%2 else 5,.008)
    # Breastwork along the back and the east side.
    for i in range(6):
        block(-.47+.188*i,.56,.46,.17,.06,.82,4 if i%2 else 5,.01)
    for i in range(4):
        block(.565,-.25+.2*i,.46,.06,.18,.82,4 if i%2 else 5,.01)
    for z in (.62,1.12):
        block(0,.52,z,1.1,.04,.08,3,.008)
        block(.535,.13,z,.04,.86,.08,3,.008)
    for x,y in ((-.56,.56),(.565,.56),(.565,-.32)):
        block(x,y,.43,.12,.12,.96,4,.02)
        lathe(x,y,[(1.39,.08),(1.43,.08),(1.53,.01)],9,4)
    diamond(0,.49,.95,.09)
    j=len(verts)
    diamond(0,0,0,.09)
    turn(j,pi/2,.6,.13)
    for k in range(j,len(verts)):
        u,v,w=verts[k]
        verts[k]=(u,v,w+.9)
    # Shield bracket and pennant at the open front corner.
    pole(-.5,-.38,2.0,.8)
    return finish('Watch platform')

def bell():
    start()
    for s in (-1,1):
        block(s*.38,0,0,.22,.4,.14,0,.03)
        block(s*.38,0,.14,.14,.14,1.36,4,.02)
        tube([(s*.38,0,.36),(s*.2,0,.16)],.035,4,4)
        block(s*.38,-.075,.18,.16,.02,.18,3,.006)
        boss(s*.38,-.085,.27,.025,8,.016,5)
        block(s*.38,-.075,1.26,.16,.02,.16,3,.006)
    block(0,0,1.44,1.0,.16,.16,4,.02)
    block(0,0,1.6,.6,.12,.06,5,.015)
    for s in (-1,1):
        block(s*.48,0,1.42,.05,.18,.2,3,.006)
    block(0,0,1.33,.1,.1,.11,3,.01)
    lathe(0,0,[(1.33,.04),(1.32,.1),(1.26,.15),(1.06,.17),(.86,.2),(.72,.25),(.64,.29),(.58,.3)],12,12)
    lathe(0,0,[(.68,.22),(.58,.24)],3,12)
    lathe(0,0,[(.66,.04),(.5,.07),(.46,.04)],11,6)
    diamond(0,-.2,.98,.05,9)
    tube([(.26,-.02,1.44),(.27,-.03,1.0),(.25,-.04,.5)],.018,6,5)
    lathe(.25,-.04,[(.36,.02),(.4,.045),(.5,.03)],6,6)
    return finish('Alarm bell')

def crossbow(x,y,z):
    block(x,y,z,.07,.05,.5,4,.01)
    block(x,y-.03,z+.32,.05,.02,.08,3,.005)
    tube([(x-.19,y-.07,z+.38),(x-.1,y-.05,z+.45),(x,y-.04,z+.47),(x+.1,y-.05,z+.45),(x+.19,y-.07,z+.38)],.016,11,4)
    tube([(x-.19,y-.07,z+.38),(x,y-.06,z+.28),(x+.19,y-.07,z+.38)],.006,6,3)
    block(x,y-.03,z+.06,.035,.03,.05,9,.004)

def rack():
    start()
    for s in (-1,1):
        x=s*.44
        block(x,0,0,.12,.44,.08,0,.02)
        block(x,0,.08,.1,.1,.98,4,.015)
        lathe(x,0,[(1.06,.07),(1.1,.07),(1.16,.01)],9,4)
        tube([(x,.03,.62),(x,.2,.08)],.03,4,4)
        block(x,-.055,.8,.12,.02,.14,3,.005)
    for i in range(5):
        block(-.34+.17*i,.03,.24,.16,.05,.72,4 if i%2 else 5,.008)
    block(0,0,.96,.98,.1,.1,4,.015)
    block(0,0,.2,.98,.1,.08,4,.015)
    diamond(0,-.05,1.01,.04)
    for x in (-.27,0,.27):
        crossbow(x,-.04,.32)
    return finish('Crossbow rack')

def beacon():
    start()
    lathe(0,0,[(0,.3),(.1,.3),(.15,.21),(.72,.15),(.78,.21),(.86,.21)],0,8)
    lathe(0,0,[(.12,.23),(.16,.23)],3,8)
    diamond(0,-.17,.42,.05,9)
    bowtie(0,-.27,.05,.05)
    lathe(0,0,[(.86,.17),(.9,.2),(.95,.2)],11,8)
    lathe(0,0,[(.92,.16),(1.03,.17),(1.07,.12)],13,8)
    for k in range(8):
        a=(k+.5)*pi/4
        c,s=cos(a),sin(a)
        tube([(.19*c,.19*s,.92),(.25*c,.25*s,1.2),(.28*c,.28*s,1.42),(.24*c,.24*s,1.56)],.017,11,4)
    for z,r in ((1.18,.25),(1.4,.28)):
        lathe(0,0,[(z,r),(z+.035,r)],3,8)
    lathe(0,0,[(1.05,.14),(1.22,.15),(1.36,.1),(1.5,.012)],14,6)
    for k in range(3):
        a=k*2*pi/3+.4
        lathe(.07*cos(a),.07*sin(a),[(1.1,.06),(1.3,.05),(1.62,.01)],14,5)
    return finish('Beacon basket')

import random
rng=random.Random(6161)
def courses(x0,x1,z0,rows,h,y=-.03,d=.14,w=.56):
    for k in range(rows):
        z=z0+k*h
        cut=sorted(set([x0,x1]+[min(max(x0+(k%2)*w/2+w*i,x0),x1) for i in range(1,int((x1-x0)/w)+2)]))
        for a,b in zip(cut,cut[1:]):
            if b-a<.05: continue
            block((a+b)/2,y-.012*rng.random(),z,b-a-.024,d,h-.024,0 if rng.random()<.6 else 1,.03)

SLIT=[(-.36,0),(.36,0),(.22,2.05),(-.22,2.05)]
def guard_wall():
    """Watch wall: stone courses, stepped battlements, a flared arrow slit and two eye pennants."""
    start()
    block(0,.09,0,2.99,.24,3.3,0,.02)
    courses(-1.49,1.49,.32,6,.5)
    for i in range(5):
        block((i-2)*.598,-.06,0,.59,.3,.32,1 if i%2 else 0,.034)
    block(0,-.03,3.28,3.0,.32,.14,1,.03)
    # Quoined pilasters at each end hide the masonry joint between slabs.
    for s in (-1,1):
        for k in range(5):
            block(s*1.27,-.09,.0+k*.656,.45 if k%2 else .4,.42,.65,k%2,.04)
    # Tall end and centre merlons, with lower steps between them.
    for x,w,h,d in ((-1.27,.45,.5,.44),(-.72,.46,.3,.3),(0,.78,.5,.3),(.72,.46,.3,.3),(1.27,.45,.5,.44)):
        block(x,-.02-(d-.3)/2,3.42,w,d,h,0 if w!=.78 else 1,.045)
    diamond(0,-.17,3.66,.08,8)
    # Flared slit: a stone frame, a dark recess and an iron-strapped shutter round a lit crack.
    plate(0,-.1,.55,SLIT,.1,1)
    # Each layer stands at least 2.5 units in front of the one behind it.
    plate(0,-.2,.55,[(u*.7,v*.92+.08) for u,v in SLIT],.012,3)
    block(0,-.222,1.02,.24,.02,1.2,4,.006)
    block(0,-.236,1.02,.05,.012,1.2,14,0)
    for z in (1.12,1.6,2.06):
        block(0,-.247,z,.27,.012,.05,3,0)
        for u in (-.09,.09): boss(u,-.255,z+.025,.012,8,.01,4)
    block(0,-.16,.42,1.0,.12,.14,1,.03)
    for s in (-1,1):
        pennant(s*.7,-.15,3.02,1.3)
        for u in (-.42,.42):
            block(s*.7+u*1.3*.75,-.1,2.96,.05,.12,.1,11,.01)
        bowtie(s*1.27,-.285,1.64,.07)
        bowtie(s*.62,-.11,.2,.06)
    return finish('Watch wall')

def guard_low():
    start()
    for i in range(5):
        block((i-2)*.598,-.04,0,.59,.34,.62,0 if i%2 else 1,.034)
        block((i-2)*.598,-.05,.6,.592,.34,.16,1,.035)
    for x in (-1.2,0,1.2):
        block(x,-.04,.76,.42,.3,.22,0,.04)
    diamond(0,-.17,.36,.07,9)
    for s in (-1,1): bowtie(s*.6,-.2,.36,.06)
    return finish('Low watch course')

parts=(pennant_post(),platform(),bell(),rack(),beacon(),guard_wall(),guard_low())
import bmesh
for ob in parts:
    bm=bmesh.new(); bm.from_mesh(ob.data)
    bmesh.ops.recalc_face_normals(bm,faces=bm.faces)
    bm.to_mesh(ob.data); bm.free()
export=runpy.run_path(str(root/'tools/room_static.py'))['export']
export(out/'mesh/nexus-guardpost.dat',b'KNGARD01',[ob.name for ob in parts],256*1024)
start()
block(0,0,-.12,3,3,.12,0,0)
tiles=[finish(name,studio(name)) for name in ('pavers','rampart','eye')]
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

post,stand,alarm,bows,fire,rampart,low=parts
for x in (-3,0,3): place(rampart,x,4.43)
for x in (-3,0,3):
    place(tiles[1],x,3,a=pi)
place(tiles[1],-3,0,a=-pi/2)
place(tiles[0],0,0)
place(tiles[2],3,0)
place(stand,0,0)
place(post,3,0)
place(alarm,0,3.6)
place(bows,-3,3.6)
place(fire,-4,4)
place(fire,4,4)
for x,y,z,p,c in [(-3,-4,7,1420,(1,.79,.6)),(4,4,6,990,(.52,.68,1)),(-4,4,1.9,60,(1,.6,.25)),(4,4,1.9,60,(1,.6,.25))]:
    data=bpy.data.lights.new('Lamp','POINT' if p<100 else 'AREA')
    data.energy=p
    data.color=c
    ob=bpy.data.objects.new('Lamp',data)
    scene.collection.objects.link(ob)
    ob.location=(x,y,z)
    if p>=100:
        data.size=5
        ob.rotation_euler=(Vector((0,1.6,1.0))-ob.location).to_track_quat('-Z','Y').to_euler()
cam=bpy.data.objects.new('Camera',bpy.data.cameras.new('Ortho'))
scene.collection.objects.link(cam)
scene.camera=cam
cam.data.type='ORTHO'
cam.location=(4,-14,10)
cam.rotation_euler=(Vector((0,1.5,1.0))-cam.location).to_track_quat('-Z','Y').to_euler()
cam.data.ortho_scale=11.6
scene.render.resolution_percentage=100
scene.render.resolution_x=1440
scene.render.resolution_y=1080
scene.render.filepath='//studio.png'
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Guardpost.blend'))
bpy.ops.render.render(write_still=True)
