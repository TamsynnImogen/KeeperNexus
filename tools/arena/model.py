"""The arena. One Blender unit is one navigable subtile.

Every piece faces -Y (south). The engine turns the bleachers, the gong and
the starting gate so they back onto a wall and face the pit.
"""
from pathlib import Path
from math import pi, sin, cos
from mathutils import Vector
import bpy
import runpy

root = Path(__file__).resolve().parents[2]
out = root/'art/arena'
(out/'mesh').mkdir(parents=True,exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = 'CYCLES'
scene.cycles.samples = 12
scene.cycles.max_bounces = 3
scene.world = bpy.data.worlds.new('Arena')
scene.world.color = (.12,.1,.1)
# tools/arena/build.sh writes the maps and PhotoCraft finishes the base colour first.
studio = runpy.run_path(str(root/'tools/room_pbr.py'),init_globals={'room':'arena','seed':2122})['studio_material']
hardware = studio('colosseum')
glow = hardware.copy()
geometry = runpy.run_path(str(root/'tools/room_geometry.py'),
    init_globals=dict(scene=scene,hardware=hardware,glow=glow,wall_names=()))
for key in ('verts','face','loft','block','turn','lathe','tube','finish','rotate','boss','start'):
    globals()[key] = geometry[key]

# Atlas slots: dark stone 0, dark stone alternate 1, pale stone 2, black iron 3,
# oak 4, light oak 5, scarlet cloth 6, red timber 7, bronze 8, gold 9, owner
# colour 10, hemp rope 11, terracotta 12, laurel relief 13, recess shadow 14
# and chalk 15.

def plate(x,y,z,outline,depth,m):
    """Extrude an anticlockwise outline in the XZ plane towards -Y."""
    loft([[(x+u,y-t,z+v) for u,v in outline] for t in (0,depth)],m)

def side(x,outline,width,m):
    """Extrude an outline in the YZ plane along +X."""
    loft([[(x+t,u,v) for u,v in outline] for t in (0,width)],m)

def bowtie(x,y,z,r,m=9):
    plate(x,y,z,[(-r,-.62*r),(0,-.2*r),(r,-.62*r),(r,.62*r),(0,.2*r),(-r,.62*r)],.025,m)

def diamond(x,y,z,r,inner=3):
    """The split gold diamond, facing -Y."""
    plate(x,y,z,[(0,-1.5*r),(r,0),(0,1.5*r),(-r,0)],.03,9)
    plate(x,y-.03,z,[(0,-1.05*r),(.14*r,0),(0,1.05*r),(-.14*r,0)],.012,inner)

def laurel(x,y,z,s,m=13,flip=1):
    """A laurel branch curving up and out, with paired leaves."""
    stem=[(x+flip*s*(.05+.5*t-.15*t*t),y,z+s*(-.3+.75*t)) for t in [i/8 for i in range(9)]]
    tube(stem,.018*s,m,4)
    for i in range(1,9):
        sx,sy,sz=stem[i]
        for k in (-1,1):
            lx,lz=flip*k*.09*s,.08*s
            plate(sx,y-.005,sz,[(0,0),(lx*.5-.02*s,lz*.5),(lx,lz),(lx*.5+.02*s,lz*.4)],.025,m)
    boss(stem[0][0],y,stem[0][2]-.03*s,.03*s,m,.025,6)

def portcullis(x0,x1,z0,z1,y,bars,rungs,spikes=True):
    for i in range(bars):
        u=x0+(x1-x0)*(i+.5)/bars
        block(u,y,z0,.045,.045,z1-z0,3,.008)
        if spikes:
            loft([[(u+a,y+b,z0-.0) for a,b in ((-.03,-.03),(.03,-.03),(.03,.03),(-.03,.03))],
                  [(u+a*.15,y+b*.15,z0-.16) for a,b in ((-.03,-.03),(.03,-.03),(.03,.03),(-.03,.03))]],3)
    for k in range(rungs):
        block((x0+x1)/2,y-.03,z0+.12+(z1-z0-.2)*k/(rungs-1),x1-x0,.03,.045,3,.006)

import random
rng=random.Random(2123)
def courses(x0,x1,z0,rows,h,y=-.03,d=.14,w=.5):
    for k in range(rows):
        z=z0+k*h
        cut=sorted(set([x0,x1]+[min(max(x0+(k%2)*w/2+w*i,x0),x1) for i in range(1,int((x1-x0)/w)+2)]))
        for a,b in zip(cut,cut[1:]):
            if b-a<.05: continue
            block((a+b)/2,y-.012*rng.random(),z,b-a-.024,d,h-.024,0 if rng.random()<.6 else 1,.03)

def streamer(x,y,z):
    """A short red victory streamer on a gilded rod, with a gold wreath."""
    tube([(x-.17,y,z),(x+.17,y,z)],.018,9,5)
    for s in (-1,1):
        lathe(x+s*.19,y,[(z-.03,.03),(z+.03,.03)],9,6)
    plate(x,y-.02,z-.03,[(-.13,0),(-.13,-.62),(0,-.52),(.13,-.62),(.13,0)],.02,6)
    tube([(x+.05*cos(t),y-.045,z-.27+.05*sin(t)) for t in [k*2*pi/10 for k in range(10)]],.009,9,4,closed=True)

def gallery(z):
    """Upper audience gallery: a cornice, small arches with red swags and a coping."""
    block(0,-.05,z,2.6,.26,.14,1,.03)
    for i in range(5):
        u=-.96+.48*i
        plate(u,-.04,z+.14,[(-.17,0),(.17,0),(.17,.28)]+[(.17*cos(pi*k/6),.28+.17*sin(pi*k/6)) for k in range(1,6)]+[(-.17,.28)],.012,14)
    for i in range(6):
        u=-1.2+.48*i
        lathe(u,-.1,[(z+.14,.05),(z+.2,.04),(z+.52,.035),(z+.56,.055),(z+.6,.055)],2,6)
    for i in range(5):
        u=-.96+.48*i
        tube([(u-.2,-.14,z+.5),(u-.1,-.15,z+.36),(u,-.16,z+.33),(u+.1,-.15,z+.36),(u+.2,-.14,z+.5)],.03,6,5)
    block(0,-.07,z+.6,2.6,.3,.12,1,.03)

def arena_wall(gate):
    """Fortress audience gallery with a portcullis arch, or a laurel wreath."""
    start()
    block(0,.09,0,2.99,.24,3.6,0,.02)
    courses(-1.49,1.49,.3,5,.46)
    for i in range(5):
        block((i-2)*.598,-.06,0,.59,.3,.3,1 if i%2 else 0,.034)
    gallery(2.6)
    block(0,-.02,3.32,3.0,.22,.14,1,.03)
    for s in (-1,1):
        for k in range(5):
            block(s*1.27,-.07,k*.68,.45 if k%2 else .4,.36,.68,k%2,.04)
        block(s*1.27,-.07,3.4,.46,.4,.3,1,.04)
        for z in (.4,1.75):
            bowtie(s*1.27,-.25,z,.06)
    if gate:
        # Recessed portcullis under a round arch, with streamers either side.
        cx,cz,r=0.,1.62,.5
        arch=[(-r,.0),(r,.0)]+[(r*cos(pi*k/10),cz+r*sin(pi*k/10)) for k in range(11)]
        plate(0,-.03,0,arch,.012,14)
        for s in (-1,1):
            for k in range(4):
                block(s*(r+.08),-.1,k*.405,.16 if k%2 else .18,.2,.4,0 if k%2 else 1,.03)
        for k in range(9):
            a=pi*(k+.5)/9
            j=len(verts)
            block(0,-.1,-.08,.18,.2,.18,0 if k!=4 else 1,.03)
            rotate(j,'Y',-(a-pi/2),(0,0,0))
            for i in range(j,len(verts)):
                u,v,w=verts[i]
                verts[i]=(u+(r+.08)*cos(a),v,cz+w+(r+.08)*sin(a))
        block(0,-.12,cz+r+.02,.26,.24,.3,1,.03)
        diamond(0,-.24,cz+r+.17,.07)
        portcullis(-r+.03,r-.03,.28,cz+.3,-.08,6,6)
        for s in (-1,1):
            streamer(s*.82,-.08,2.3)
            laurel(s*.95,-.11,1.0,.9,flip=s)
    else:
        # A laurel wreath round the split diamond, between two streamers.
        laurel(-.08,-.11,1.25,1.1,flip=-1)
        laurel(.08,-.11,1.25,1.1,flip=1)
        block(0,-.06,1.12,.5,.1,.3,1,.03)
        diamond(0,-.12,1.62,.12)
        for s in (-1,1):
            streamer(s*.72,-.08,2.3)
            bowtie(s*.45,-.1,.55,.07)
    return finish('Gallery gate' if gate else 'Gallery wreath')

def arena_low():
    start()
    for i in range(5):
        block((i-2)*.598,-.04,0,.59,.3,.6,0 if i%2 else 1,.034)
        block((i-2)*.598,-.05,.58,.592,.32,.16,1,.035)
    for x in (-1.2,0,1.2):
        block(x,-.04,.74,.42,.28,.22,0,.04)
    for i in range(4):
        u=-.9+.6*i
        tube([(u-.28,-.22,.5),(u-.14,-.23,.38),(u,-.235,.35),(u+.14,-.23,.38),(u+.28,-.22,.5)],.03,6,5)
    diamond(0,-.2,.85,.06)
    return finish('Low arena course')

def bleachers():
    """Three tiers of oak seats between stone wedges, with red swags at the front."""
    start()
    wedge=[(.28,0),(-.27,0),(-.27,.36),(.28,1.24)]
    for s in (-1,1):
        side(s*1.18-.09,[(u,v) for u,v in wedge],.18,0)
        block(s*1.18,.19,1.18,.24,.18,.18,1,.03)
        diamond(s*1.18,-.27,.6,.05)
        bowtie(s*1.18,-.27,.2,.04)
    block(0,.2,0,2.2,.12,1.1,1,.02)
    for k in range(3):
        y0=-.22+.15*k
        z=.38+.3*k
        block(0,y0+.1,0,2.18,.2,z-.05,0 if k%2 else 1,.02)
        block(0,y0+.06,z-.05,2.22,.24,.06,5,.012)
        block(0,y0-.05,z-.17,2.18,.025,.12,4,.006)
        for u in (-.6,0,.6):
            block(u,y0-.02,z-.15,.08,.08,.1,4,.01)
    for u in (-.9,0,.9):
        boss(u,-.27,.32,.055,9,.03,8)
    for a,b in ((-.9,0),(0,.9)):
        tube([(a,-.27,.32),(a+.2,-.27,.2),((a+b)/2,-.27,.16),(b-.2,-.27,.2),(b,-.27,.32)],.03,6,5)
    for u in (-.9,.9):
        plate(u,-.27,.3,[(-.05,0),(-.06,-.26),(0,-.2),(.06,-.26),(.05,0)],.02,6)
    return finish('Bleachers')

def starting_gate():
    """Stone posts, a red timber frame, a pulley and a spiked portcullis."""
    start()
    for s in (-1,1):
        x=s*.56
        block(x,0,0,.32,.3,.18,1,.03)
        block(x,0,.18,.26,.26,1.42,0,.03)
        block(x,0,1.6,.3,.3,.1,1,.02)
        diamond(x,-.13,1.05,.05)
        bowtie(x,-.13,.4,.04)
        block(x,0,1.7,.12,.16,.34,7,.015)
    block(0,0,1.7,1.4,.18,.1,7,.015)
    block(0,0,1.95,1.4,.18,.12,7,.015)
    for s in (-1,1):
        block(s*.64,-.1,1.71,.06,.02,.34,3,.004)
    # Pulley drum with hemp rope wound round it.
    j=len(verts)
    lathe(0,0,[(-.16,.1),(-.13,.1),(-.13,.075),(.13,.075),(.13,.1),(.16,.1)],4,10)
    rotate(j,'Y',pi/2,(0,0,2.17))
    j=len(verts)
    lathe(0,0,[(-.11,.088),(.11,.088)],11,10)
    rotate(j,'Y',pi/2,(0,0,2.17))
    for s in (-1,1):
        block(s*.22,0,2.07,.04,.08,.2,3,.006)
    tube([(.1,-.09,2.15),(.12,-.11,1.6),(.12,-.11,.95)],.015,11,4)
    tube([(.12+.06*cos(t),-.11,.89+.06*sin(t)) for t in [k*2*pi/10 for k in range(10)]],.012,3,4,closed=True)
    portcullis(-.38,.38,.2,1.6,-.02,6,6)
    return finish('Starting gate')

def gong():
    """A bronze gong with a laurel ring, hung in a red timber frame."""
    start()
    for s in (-1,1):
        block(s*.48,0,0,.24,.26,.12,0,.03)
        block(s*.48,0,.12,.12,.14,1.5,7,.02)
        bowtie(s*.48,-.135,.06,.04)
        tube([(s*.48,.0,.45),(s*.3,0,.14)],.03,7,4)
    block(0,0,1.6,1.16,.18,.12,7,.02)
    block(0,0,1.72,.7,.14,.06,7,.012)
    block(0,-.1,1.6,.18,.02,.12,9,.004)
    diamond(0,-.12,1.66,.035)
    for s in (-1,1):
        tube([(s*.14,0,1.6),(s*.12,-.02,1.32)],.012,3,4)
    j=len(verts)
    lathe(0,0,[(-.03,.37),(.0,.4),(.03,.38),(.04,.2),(.05,.06)],8,16)
    rotate(j,'X',pi/2,(0,0,.92))
    for k in range(12):
        a=k*2*pi/12
        plate(.27*cos(a),-.05,.92+.27*sin(a),[(-.02,-.04),(.02,-.04),(.0,.05)],.012,9)
    diamond(0,-.06,.92,.07,inner=10)
    tube([(.62,-.16,.08),(.66,-.2,.62)],.02,4,4)
    lathe(.67,-.2,[(.6,.04),(.66,.06),(.72,.04)],6,6)
    return finish('Gong')

def victory_cup():
    """A gilded winged cup on a stone base."""
    start()
    block(0,0,0,.62,.62,.1,1,.03)
    block(0,0,.1,.5,.5,.5,0,.03)
    block(0,0,.6,.56,.56,.08,1,.02)
    diamond(0,-.25,.36,.06)
    for s in (-1,1):
        bowtie(s*.17,-.25,.18,.035)
    lathe(0,0,[(.68,.14),(.72,.14),(.76,.06),(.9,.04),(.94,.07),(.98,.05),(1.04,.12),(1.16,.2),(1.26,.22),(1.3,.2)],9,10)
    lathe(0,0,[(1.27,.18),(1.29,.18)],8,10)
    for s in (-1,1):
        tube([(s*.18,0,1.22),(s*.29,0,1.18),(s*.27,0,1.02),(s*.15,0,1.0)],.02,9,5)
        for k in range(4):
            j=len(verts)
            plate(0,0,0,[(0,-.02),(.14+.03*k,-.03),(.2+.04*k,.02),(0,.03)],.02,9)
            rotate(j,'Y',-(.5+.32*k),(0,0,0))
            for i in range(j,len(verts)):
                u,v,w=verts[i]
                verts[i]=(s*(u*1.0)+s*.2,v+.01,w+1.22)
    diamond(0,-.215,1.13,.035,inner=10)
    return finish('Victory cup')

# The ladder slab pieces are modelled in the slab's own frame: origin at its
# centre on the rim, the wall to the west (-X), the pit to the east (+X) and
# the north rim at +Y. The shaft steps down one subtile at a time from X=-.5
# to the pit edge at X=1.5, three subtiles below the rim.

def trapdoor():
    """The oak coaming round the shaft; the engine swings the two leaves."""
    start()
    for s in (-1,1):
        # Coaming along the shaft edge, with iron caps at the ends.
        block(.46,s*1.56,0,2.0,.13,.09,4,.015)
        for u in (-.46,1.38):
            block(u,s*1.56,0,.17,.17,.12,3,.012)
            block(u,s*1.56,.12,.08,.08,.03,9,.006)
    return finish('Trapdoor')

def trapdoor_leaf():
    """One cellar door leaf, shut. The hinge runs along X through the origin,
    at the leaf's top face, and the leaf reaches 1.5 towards -Y. The engine
    turns it about the hinge to open it over onto the rim."""
    start()
    for i in range(5):
        u=-.76+.38*i
        block(u,-.75,-.07,.36,1.46,.07,4 if i%2 else 5,.01)
    for off in (.25,1.2):
        for z in (0,-.092):
            block(0,-off,z,1.94,.08,.022,3,.005)
        for u in (-.76,0,.76):
            block(u,-off,.02,.04,.04,.012,9,.004)
    for u in (-.6,.6):
        block(u,-.05,-.08,.18,.14,.1,3,.01)
    # Iron ring pull at the free edge.
    tube([(.07*cos(t),-1.36+.07*sin(t),.015) for t in [k*2*pi/10 for k in range(10)]],.012,3,4,closed=True)
    block(0,-1.44,0,.08,.05,.03,3,.004)
    return finish('Trapdoor leaf')

def ladder():
    """A broad oak ladder from the trapdoor down to the foot of the shaft."""
    start()
    top,foot=(-.62,.02),(1.42,-1.98)
    for s in (-1,1):
        y=s*1.3
        # Stringers carry on above the rim as hand holds with iron hoops.
        tube([(-.72,y,.72),(top[0],y,top[1]),(foot[0],y,foot[1])],.055,4,6)
        tube([(-.72,y,.72),(-.6,y,.82),(-.48,y,.72)],.025,3,5)
        block(foot[0],y,foot[1]-.02,.16,.16,.05,3,.01)
    n=7
    for k in range(n):
        t=(k+.5)/n
        x,z=top[0]+(foot[0]-top[0])*t,top[1]+(foot[1]-top[1])*t
        block(x,0,z-.03,.2,2.5,.06,5 if k%2 else 4,.012)
        for s in (-1,1):
            block(x,s*1.22,z-.01,.07,.08,.08,3,.006)
    return finish('Ladder')

def gate_grille():
    """The portcullis: an iron grille with spiked feet and a gilded top bar."""
    start()
    portcullis(-1.3,1.3,.12,2.28,0,9,5)
    block(0,0,2.26,2.66,.09,.08,3,.012)
    block(0,0,.06,2.66,.07,.06,3,.01)
    diamond(0,-.06,2.1,.05)
    return finish('Portcullis')

def gate_frame():
    """Timber posts, a red lintel and a winch over the portcullis."""
    start()
    for s in (-1,1):
        x=s*1.36
        block(x,0,-3,.18,.3,4.1,7,.02)
        block(x,0,-3,.26,.36,.14,1,.02)
        block(x,0,-.02,.24,.34,.08,3,.012)
        bowtie(x,-.16,.5,.04)
        for z in (-2.3,-1.3):
            block(x,0,z,.2,.32,.05,3,.008)
    block(0,0,1.0,2.9,.3,.16,7,.02)
    block(0,0,1.16,2.8,.22,.06,7,.012)
    diamond(0,-.16,1.08,.045)
    # Brackets for the winch, which the engine turns with the portcullis.
    for s in (-1,1):
        block(s*.6,0,1.22,.06,.12,.24,3,.008)
    return finish('Gate frame')

def winch():
    """The winch drum wound with chain, centred on its axle along X, with spokes
    and a crank so it is seen to turn."""
    start()
    j=len(verts)
    lathe(0,0,[(-.5,.11),(-.46,.11),(-.46,.085),(.46,.085),(.46,.11),(.5,.11)],4,10)
    rotate(j,'Y',pi/2,(0,0,0))
    j=len(verts)
    lathe(0,0,[(-.4,.096),(.4,.096)],3,10)
    rotate(j,'Y',pi/2,(0,0,0))
    for s in (-1,1):
        for k in range(4):
            a=k*pi/4
            j=len(verts)
            block(0,0,-.15,.03,.035,.3,7,.004)
            rotate(j,'X',a+pi/4,(s*.52,0,0))
    block(.6,0,-.02,.2,.04,.04,3,.004)
    block(.7,0,-.02,.04,.04,.2,3,.004)
    block(.75,-.1,.16,.12,.04,.04,9,.004)
    return finish('Winch')

parts=(arena_wall(True),arena_wall(False),arena_low(),bleachers(),starting_gate(),gong(),victory_cup(),
       trapdoor(),ladder(),gate_grille(),gate_frame(),trapdoor_leaf(),winch())
import bmesh
for ob in parts:
    bm=bmesh.new(); bm.from_mesh(ob.data)
    bmesh.ops.recalc_face_normals(bm,faces=bm.faces)
    bm.to_mesh(ob.data); bm.free()
export=runpy.run_path(str(root/'tools/room_static.py'))['export']
export(out/'mesh/nexus-arena.dat',b'KNAREN01',[ob.name for ob in parts],384*1024)
start()
block(0,0,-.12,3,3,.12,0,0)
tiles=[finish(name,studio(name)) for name in ('sand','kerb','sun')]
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

gate,wreath,low,seats,pen,bell,cup,hatch,steps,grille,frame,leaf,drum=parts
place(wreath,-3,4.43); place(gate,0,4.43); place(wreath,3,4.43)
for x in (-3,0,3):
    place(tiles[1],x,3,a=pi)
place(tiles[0],-3,0)
place(tiles[2],0,0)
place(tiles[0],3,0)
place(seats,-3,3.8)
place(bell,3,3.9)
place(hatch,-3,-3.5); place(steps,-3,-3.5); place(frame,-1.5,-3.5,a=pi/2); place(grille,-1.5,-3.5,-.6,a=pi/2); place(leaf,-2.5,-2,.07); place(leaf,-2.5,-5,.07,a=pi)
place(cup,-3,0)
for x,y,z,p,c in [(-3,-4,7,1420,(1,.86,.7)),(4,4,6,990,(.9,.8,.75))]:
    data=bpy.data.lights.new('Lamp','AREA')
    data.energy=p
    data.color=c
    ob=bpy.data.objects.new('Lamp',data)
    scene.collection.objects.link(ob)
    ob.location=(x,y,z)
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
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Arena.blend'))
bpy.ops.render.render(write_still=True)
