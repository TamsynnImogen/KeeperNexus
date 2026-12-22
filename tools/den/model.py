"""The beast den. One Blender unit is one navigable subtile.

Every piece faces -Y (south). The engine turns the troughs and scratching
posts so they back onto a wall, and swings the gate leaves.
"""
from pathlib import Path
from math import pi, sin, cos
from mathutils import Vector
import bpy
import runpy

root = Path(__file__).resolve().parents[2]
out = root/'art/den'
(out/'mesh').mkdir(parents=True,exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = 'CYCLES'
scene.cycles.samples = 12
scene.cycles.max_bounces = 3
scene.world = bpy.data.worlds.new('Den')
scene.world.color = (.12,.1,.1)
# tools/arena/build.sh writes the maps and PhotoCraft finishes the base colour first.
studio = runpy.run_path(str(root/'tools/room_pbr.py'),init_globals={'room':'den','seed':2223})['studio_material']
hardware = studio('denkit')
glow = hardware.copy()
geometry = runpy.run_path(str(root/'tools/room_geometry.py'),
    init_globals=dict(scene=scene,hardware=hardware,glow=glow,wall_names=()))
for key in ('verts','face','loft','block','turn','lathe','tube','finish','rotate','boss','start'):
    globals()[key] = geometry[key]

# Atlas slots: black basalt 0, basalt alternate 1, umber rock 2, black iron 3,
# dark timber 4, light timber 5, ivory tusk 6, bone 7, moss 8, gold 9, owner
# colour 10, hemp rope 11, shaggy fur 12, green hide 13, recess shadow 14 and
# trough water 15.

def plate(x,y,z,outline,depth,m):
    """Extrude an anticlockwise outline in the XZ plane towards -Y."""
    loft([[(x+u,y-t,z+v) for u,v in outline] for t in (0,depth)],m)

def bowtie(x,y,z,r,m=9):
    plate(x,y,z,[(-r,-.62*r),(0,-.2*r),(r,-.62*r),(r,.62*r),(0,.2*r),(-r,.62*r)],.025,m)

def diamond(x,y,z,r):
    """The split gold diamond, facing -Y."""
    plate(x,y,z,[(0,-1.5*r),(r,0),(0,1.5*r),(-r,0)],.03,9)
    plate(x,y-.03,z,[(0,-1.05*r),(.14*r,0),(0,1.05*r),(-.14*r,0)],.012,0)

import random
rng=random.Random(2224)

def rough_block(x,y,z,w,d,h,m,bevel=.05):
    """A slightly irregular rock block."""
    j=len(verts)
    block(x,y,z,w,d,h,m,bevel)
    for i in range(j,len(verts)):
        u,v,t=verts[i]
        k=(round(u*7.1)+round(v*5.3)+round(t*3.7))%5
        verts[i]=(u+.012*(k-2),v+.01*((k*3)%5-2),t+.012*((k*2)%5-2))

def claws(x,y,z,s=1.):
    """Three parallel claw scratches cut into a face."""
    for k in range(3):
        u=x+(k-1)*.07*s
        plate(u,y,z+.02*k,[(-.012,0),(.012,0),(.05*s+.01,.32),(.05*s-.01,.32)],.008,14)

def moss(x,y,z,r=.1):
    for k in range(5):
        a=k*1.3
        plate(x+r*.6*cos(a),y-.005,z,[(0,0),(.04,.02),(.02,r*.9),(-.03,r*.6)],.02,8)

def bone_clamp(x,y,z,s=1.):
    """A wide bone clamp with a dished middle, riveted to the bars."""
    plate(x,y,z,[(-.17*s,-.09*s),(-.08*s,-.06*s),(.08*s,-.06*s),(.17*s,-.09*s),(.15*s,.0),
                 (.17*s,.09*s),(.08*s,.06*s),(-.08*s,.06*s),(-.17*s,.09*s),(-.15*s,0)],.06,7)
    block(x,y-.06,z-.03,.06,.03,.06,3,.01)

def bars(x0,x1,z0,z1,y,count,m=4):
    """Stout timber bars between two rails, held by bone clamps."""
    for i in range(count):
        u=x0+(x1-x0)*(i+.5)/count
        tube([(u,y,z0),(u+.01*rng.random(),y,z1)],.075,m,7)
        for k in range(2):
            plate(u-.03,y-.07,z0+.3+k*.55,[(0,0),(.025,.0),(.04,.18),(.02,.18)],.006,14)
    for z in (z0+.12,z1-.12):
        tube([(x0-.05,y-.05,z),(x1+.05,y-.05,z)],.08,4,7)
    for i in range(count-1):
        u=x0+(x1-x0)*(i+1)/count
        for z in (z0+.12,z1-.12):
            bone_clamp(u,y-.12,z)

def squeeze(j,limit=1.49):
    """Keep a panel's jittered rock within one slab's width."""
    widest=max(abs(verts[i][0]) for i in range(j,len(verts)))
    for i in range(j,len(verts)):
        u,v,w=verts[i]
        verts[i]=(u*limit/widest,v,w)

def den_wall():
    """Basalt with a band of timber bars, bone clamps, claw scratches and moss."""
    start()
    block(0,.09,0,2.99,.24,3.6,0,.02)
    # Dark recess behind the bars.
    block(0,-.02,.35,2.0,.06,2.4,14,.01)
    for s in (-1,1):
        for k in range(6):
            h=.6 if k%2 else .55
            rough_block(s*1.24,-.08,sum(.6 if q%2 else .55 for q in range(k)),.5,.34,h-.02,k%2,.05)
        diamond(s*1.24,-.24,2.2,.08)
        claws(s*1.24,-.25,.75,s)
        bowtie(s*1.24,-.25,1.45,.06)
        moss(s*1.0,-.25,.0,.14)
    for i in range(5):
        rough_block((i-2)*.6,-.07,0,.58,.34,.34,1 if i%2 else 0,.05)
        rough_block((i-2)*.6,-.07,2.75,.58,.34,.3,i%2,.05)
    bars(-.95,.95,.34,2.75,-.06,5)
    # Heavy coping, with a moss tuft or two.
    for i in range(4):
        rough_block((i-1.5)*.75,-.05,3.05,.74,.4,.32,1,.06)
    for s in (-1,1):
        bowtie(s*1.24,-.255,3.2,.05)
    moss(.55,-.255,3.05,.1)
    squeeze(0)
    return finish('Den wall')

def den_low():
    start()
    for i in range(5):
        rough_block((i-2)*.598,-.04,0,.59,.3,.6,0 if i%2 else 1,.04)
        rough_block((i-2)*.598,-.05,.58,.592,.32,.16,1,.04)
    for x in (-.9,.9):
        claws(x,-.205,.12)
    bowtie(0,-.21,.32,.05)
    squeeze(0)
    return finish('Low den course')

def rune(x,y,z,r):
    """An owner-coloured claw rune, three slashes under a dot, facing -Y."""
    for k in range(3):
        u=x+(k-1)*.5*r
        plate(u,y,z-r,[(-.1*r,0),(.1*r,0),(.28*r,1.3*r),(.08*r,1.3*r)],.015,10)
    plate(x,y,z+.55*r,[(0,-.2*r),(.2*r,0),(0,.2*r),(-.2*r,0)],.015,10)

def curved_tusk(base,toward,height,r0,reach,bands=(2,5)):
    """An ivory tusk rising from base and curling over towards a point."""
    bx,by,bz=base
    tx,ty=toward
    pts=[]
    for i in range(9):
        t=i/8
        pts.append((bx+(tx-bx)*reach*t**1.8,by+(ty-by)*reach*t**1.8,bz+height*t**.65))
    for i in range(8):
        tube([pts[i],pts[i+1]],r0*(1-.82*i/8)+.012,6,7)
    for i in bands:
        lathe(pts[i][0],pts[i][1],[(pts[i][2]-.045,r0*(1-.82*i/8)+.03),(pts[i][2]+.045,r0*(1-.82*i/8)+.03)],3,7)

def burrow():
    """The beast burrow: a ragged basalt mouth round the centre subtile's
    shaft, a lower jaw of ivory teeth at the lip, roots hanging into the dark,
    and four great tusks on rune-cut boulders in the corner subtiles."""
    start()
    # Rim stones on the eight surrounding subtiles, low enough to walk over.
    n=16
    for k in range(n):
        a=2*pi*(k+.5)/n
        r=.5/max(abs(cos(a)),abs(sin(a)))*.98+.17
        j=len(verts)
        rough_block(0,0,0,.36+.06*(k%3),.3,.1+.05*((k*5)%3),1 if k%2 else 0,.05)
        rotate(j,'Z',a+pi/2,(0,0,0))
        for i in range(j,len(verts)):
            u,v,w=verts[i]
            u,v=u+r*cos(a),v+r*sin(a)
            # Keep every stone outside the square mouth, where the hatch lies.
            edge=max(abs(u),abs(v))
            if edge<.505:
                u,v=u*.505/edge,v*.505/edge
            verts[i]=(u,v,w)
    # Lower jaw: teeth leaning in towards the lip, clear of the hatch.
    for k in range(12):
        a=2*pi*(k+.25)/12
        r=.5/max(abs(cos(a)),abs(sin(a)))
        x,y=r*cos(a),r*sin(a)
        h=.2+.08*(k%2)
        tube([(x*1.26,y*1.26,.04),(x*1.17,y*1.17,h*.7),(x*1.11,y*1.11,h)],.04,6 if k%3 else 7,6)
    # Hanging roots and a dark collar in the shaft.
    for k in range(4):
        a=2*pi*k/4+.4
        tube([(.44*cos(a),.44*sin(a),-.02),(.4*cos(a+.2),.4*sin(a+.2),-.35),(.3*cos(a+.3),.3*sin(a+.3),-.7)],.035,4,5)
    for k in range(8):
        a=2*pi*(k+.5)/8
        moss(.62*cos(a),.62*sin(a),.08,.07)
    # Corner boulders with gold diamonds and owner runes, each carrying a tusk
    # that curls in over the mouth like an upper jaw.
    for cx,cy in ((-1,-1),(1,-1),(-1,1),(1,1)):
        rough_block(cx,cy,0,.5,.5,.42,1,.07)
        rough_block(cx*1.02,cy*1.02,.4,.36,.36,.16,0,.05)
        curved_tusk((cx*1.0,cy*1.0,.5),(0,0),.95,.14,.64,bands=(1,3))
    # Marks on the boulders' room-facing sides.
    for cx,cy in ((-1,-1),(1,-1),(-1,1),(1,1)):
        if cy>0:
            diamond(cx,cy-.255,.26,.05)
        else:
            j=len(verts)
            rune(0,-.255,.22,.07)
            rotate(j,'Z',pi,(0,0,0))
            for i in range(j,len(verts)):
                u,v,w=verts[i]
                verts[i]=(u+cx,v+cy,w)
        j=len(verts)
        if cx>0:
            rune(0,-.255,.22,.07)
            rotate(j,'Z',-pi/2,(0,0,0))
        else:
            rune(0,-.255,.22,.07)
            rotate(j,'Z',pi/2,(0,0,0))
        for i in range(j,len(verts)):
            u,v,w=verts[i]
            verts[i]=(u+cx,v+cy,w)
    return finish('Beast burrow')

def hatch_leaf():
    """One leaf of the burrow hatch, hinged along its edge at the origin and
    reaching .5 along -Y to the middle of the shaft. Heavy planks, iron
    straps, bone clamps and, on the north leaf's edge, a ring latch."""
    start()
    for i in range(4):
        x=-.375+.25*i
        block(x,-.25,0,.235,.49,.07,4 if i%2 else 5,.015)
    for x in (-.3,.3):
        block(x,-.25,.07,.07,.5,.025,3,.006)
        for y in (-.08,-.25,-.42):
            block(x,y,.095,.03,.03,.02,3,.004)
    block(0,-.03,.07,.98,.06,.05,3,.01)
    j=len(verts)
    bone_clamp(0,0,0,.8)
    rotate(j,'X',-pi/2,(0,0,0))
    for i in range(j,len(verts)):
        u,v,w=verts[i]
        verts[i]=(u,v-.28,w+.07)
    lathe(0,-.36,[(.07,.04),(.11,.04)],3,8)
    tube([(.09*cos(t),-.36+.09*sin(t),.125) for t in [k*2*pi/12 for k in range(12)]],.018,3,5,closed=True)
    return finish('Hatch leaf')

def nest():
    """A hollow stump lined with shaggy fur, with a hide pennant and toadstools."""
    start()
    n=14
    for k in range(n):
        a=2*pi*k/n
        h=.62+.18*((k*7)%5)/4
        j=len(verts)
        block(0,0,0,.2,.1,h,4 if k%3 else 5,.02)
        rotate(j,'Z',a+pi/2,(0,0,0))
        for i in range(j,len(verts)):
            u,v,w=verts[i]
            verts[i]=(u+.46*cos(a),v+.46*sin(a),w)
    # Roots splaying out over the floor.
    for k in range(6):
        a=2*pi*k/6+.3
        tube([(.42*cos(a),.42*sin(a),.25),(.6*cos(a),.6*sin(a),.08),(.78*cos(a+.15),.78*sin(a+.15),.0)],.06,4,5)
    lathe(0,0,[(0,.42),(.08,.42),(.12,.3)],4,12)
    # Fur heaped in the hollow and spilling over the rim.
    lathe(0,0,[(.12,.4),(.42,.38),(.58,.28),(.66,.1),(.68,.04)],12,12)
    for k in range(10):
        a=2*pi*k/10
        plate(.3*cos(a),.3*sin(a),.55,[(-.08,0),(.08,0),(0,.16)],.06,12)
    plate(.1,-.47,.15,[(-.14,.45),(.14,.45),(.14,.05),(0,-.05),(-.14,.05)],.02,13)
    diamond(.1,-.5,.27,.05)
    for k,(a,h) in enumerate(((2.4,.32),(2.7,.24))):
        lathe(.5*cos(a),.5*sin(a),[(h-.02,.02),(h,.09),(h+.03,.07)],2,8)
    return finish('Nest')

def trough():
    """A long rough rock drinking trough, with water and gold keys."""
    start()
    rough_block(0,0,0,1.7,.52,.12,1,.04)
    for s in (-1,1):
        rough_block(0,s*.2,.12,1.62,.11,.32,0,.04)
        rough_block(s*.75,0,.12,.12,.3,.32,0,.04)
    block(0,0,.12,1.4,.3,.22,15,.01)
    diamond(0,-.255,.28,.05)
    for s in (-1,1):
        bowtie(s*.5,-.255,.28,.04)
    moss(-.6,-.25,.0,.08)
    return finish('Trough')

def scratch_post():
    """A low gnawed scratching post wound in rope, on a rock footing."""
    start()
    rough_block(0,0,0,.52,.52,.26,1,.05)
    diamond(0,-.265,.13,.05)
    lathe(0,0,[(.26,.15),(1.0,.13),(1.15,.11)],4,9)
    for k in range(6):
        a=2*pi*k/6
        plate(.1*cos(a),.1*sin(a)-.0,1.12,[(-.04,0),(.04,0),(.01,.22+.08*(k%3))],.05,5)
    for k in range(14):
        z=.42+.035*k
        lathe(0,0,[(z,.165),(z+.03,.165)],11,10)
    for k in range(3):
        plate(0,-.14,.85+.05*k,[(-.05,0),(.05,0),(.04,.03),(-.04,.03)],.01,14)
    moss(.18,-.26,.0,.07)
    return finish('Scratching post')

def stake():
    """A rough-hewn stake lashed with rope, for the corners of the log edge."""
    start()
    lathe(0,0,[(0,.11),(.55,.1),(.6,.07),(.82,.02)],4,7)
    for k in range(4):
        lathe(0,0,[(.18+.03*k,.125),(.2+.03*k,.125)],11,8)
    return finish('Stake')

parts=(den_wall(),den_low(),burrow(),hatch_leaf(),nest(),trough(),scratch_post(),stake())
import bmesh
for ob in parts:
    bm=bmesh.new(); bm.from_mesh(ob.data)
    bmesh.ops.recalc_face_normals(bm,faces=bm.faces)
    bm.to_mesh(ob.data); bm.free()
export=runpy.run_path(str(root/'tools/room_static.py'))['export']
export(out/'mesh/nexus-den.dat',b'KNBDEN01',[ob.name for ob in parts],256*1024)
start()
block(0,0,-.12,3,3,.12,0,0)
tiles=[finish(name,studio(name)) for name in ('dirt','logedge','hollow')]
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

wall,low,frame,leaf,bed,water,post,peg=parts
place(wall,-3,4.43); place(wall,0,4.43); place(wall,3,4.43)
for x in (-3,0,3):
    place(tiles[1],x,3,a=pi)
place(tiles[0],-3,0); place(tiles[0],0,0); place(tiles[2],3,0)
place(frame,0,0); place(leaf,0,.5); place(leaf,0,-.5,a=pi)
place(water,-3,3.95); place(post,3,3.95); place(bed,-3,.3); place(peg,4.3,-1.3)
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
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Den.blend'))
bpy.ops.render.render(write_still=True)
