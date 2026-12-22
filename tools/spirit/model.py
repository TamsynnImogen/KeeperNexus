"""The spirit chamber. One Blender unit is one navigable subtile.

Every piece faces -Y (south). The engine turns the biers and urns so they
back onto a wall, spins the lantern's rings and floats its wisp.
"""
from pathlib import Path
from math import pi, sin, cos
from mathutils import Vector
import bpy
import runpy

root = Path(__file__).resolve().parents[2]
out = root/'art/spirit'
(out/'mesh').mkdir(parents=True,exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = 'CYCLES'
scene.cycles.samples = 12
scene.cycles.max_bounces = 3
scene.world = bpy.data.worlds.new('Spirit')
scene.world.color = (.08,.09,.12)
# tools/spirit/build.sh writes the maps and PhotoCraft finishes the base colour first.
studio = runpy.run_path(str(root/'tools/room_pbr.py'),init_globals={'room':'spirit','seed':2323})['studio_material']
hardware = studio('spiritkit')
glow = hardware.copy()
geometry = runpy.run_path(str(root/'tools/room_geometry.py'),
    init_globals=dict(scene=scene,hardware=hardware,glow=glow,wall_names=()))
for key in ('verts','face','loft','block','turn','lathe','tube','finish','rotate','boss','start'):
    globals()[key] = geometry[key]

# Atlas slots: dusk stone 0, dusk stone alternate 1, pale silver stone 2,
# polished silver 3, dark silver 4, frosted glass 5, spectral wisp 6, pearl
# shroud 7, blue crystal 8, gold 9, owner colour 10, candle wax 11, flame 12,
# slate 13, recess shadow 14 and cold light 15.

def plate(x,y,z,outline,depth,m):
    """Extrude an anticlockwise outline in the XZ plane towards -Y."""
    loft([[(x+u,y-t,z+v) for u,v in outline] for t in (0,depth)],m)

def bowtie(x,y,z,r,m=9):
    plate(x,y,z,[(-r,-.62*r),(0,-.2*r),(r,-.62*r),(r,.62*r),(0,.2*r),(-r,.62*r)],.02,m)

def diamond(x,y,z,r,m=3):
    """The split silver diamond, facing -Y."""
    plate(x,y,z,[(0,-1.5*r),(r,0),(0,1.5*r),(-r,0)],.025,m)
    plate(x,y-.025,z,[(0,-1.05*r),(.14*r,0),(0,1.05*r),(-.14*r,0)],.01,14)

def keyhole(r,h,n=6):
    """A keyhole arch outline, anticlockwise in XZ: straight jambs up to h,
    a horseshoe head that swells past the jambs, and a pointed crown."""
    right=[(r,h)]
    for k in range(n):
        t=-.35+(pi/2+.25)*k/(n-1)
        right.append((r*1.12*cos(t),h+r*.2+r*1.12*sin(t)))
    right.append((0,h+r*1.6))
    left=[(-u,v) for u,v in reversed(right[:-1])]
    return [(r,0)]+right+left+[(-r,0)]

def urn(x,y,z,s=1.,m=5):
    """A slender capped spirit urn of frosted glass with a wisp inside."""
    lathe(x,y,[(z,.07*s),(z+.06*s,.07*s),(z+.08*s,.05*s)],3,8)
    lathe(x,y,[(z+.08*s,.06*s),(z+.18*s,.11*s),(z+.42*s,.11*s),(z+.5*s,.07*s),(z+.53*s,.05*s)],m,8)
    pts=[(x+.06*s*cos(t*7),y-.11*s-.006,z+.14*s+.3*s*t) for t in [i/10 for i in range(11)]]
    tube(pts,.016*s,6,4)
    lathe(x,y,[(z+.53*s,.06*s),(z+.58*s,.06*s),(z+.6*s,.035*s),(z+.66*s,.02*s)],3,8)
    lathe(x,y,[(z+.66*s,.025*s),(z+.72*s,.04*s),(z+.78*s,.01*s)],3,4)

def fluted_pier(x,y,z0,z1,w):
    """A slender fluted pier with silver base and capital bands."""
    block(x,y,z0,w,.26,.14,1,.02)
    block(x,y,z0+.14,w*.9,.22,.05,3,.01)
    n=4
    for i in range(n):
        u=x-w*.36+w*.72*i/(n-1)
        tube([(u,y-.1,z0+.19),(u,y-.1,z1-.2)],.032,0,6)
    block(x,y+.02,z0+.19,w*.8,.2,z1-z0-.39,0,.01)
    block(x,y,z1-.2,w*.9,.22,.05,3,.01)
    block(x,y,z1-.15,w,.26,.15,1,.02)

def spirit_wall():
    """Dusk stone with three fluted piers and two keyhole niches holding urns."""
    start()
    block(0,.09,0,2.99,.24,3.6,0,.02)
    # Courses between the piers.
    for row in range(6):
        for k in range(4):
            x=-1.12+.75*k+(.3 if row%2 else 0)
            if abs(x)>1.3: continue
            block(x,-.02,.3+row*.5,.72 if abs(x)<1.1 else .4,.08,.48,(row+k)%2,.02)
    for cx in (-.65,.65):
        plate(cx,-.07,.62,keyhole(.25,.85),.02,14)
        frame=keyhole(.28,.85)
        tube([(cx+u,-.1,.62+v) for u,v in frame[1:-1]],.022,3,5)
        block(cx,-.09,.55,.6,.14,.07,2,.01)
        urn(cx,-.12,.62,1.25,5)
        diamond(cx,-.07,2.25,.06)
        bowtie(cx,-.08,.32,.05)
    for x in (-1.3,0,1.3):
        fluted_pier(x,-.04,0,3.2,.36)
    for x in (-1.3,1.3):
        bowtie(x,-.17,1.5,.05)
    diamond(0,-.17,1.6,.06)
    # Base and cornice.
    for i in range(5):
        block((i-2)*.598,-.05,0,.59,.32,.3,1 if i%2 else 0,.03)
    for i in range(4):
        block((i-1.5)*.75,-.06,3.2,.745,.4,.3,1,.04)
        block((i-1.5)*.75,-.09,3.18,.745,.1,.04,3,.01)
    return finish('Spirit wall')

def spirit_low():
    start()
    for i in range(5):
        block((i-2)*.598,-.04,0,.59,.3,.6,0 if i%2 else 1,.03)
        block((i-2)*.598,-.05,.58,.592,.32,.14,1,.03)
        block((i-2)*.598,-.205,.55,.5,.03,.035,3,.008)
    for x in (-.9,0,.9):
        diamond(x,-.19,.3,.05)
    return finish('Low spirit course')

def lantern():
    """Stepped plinth and three tall swept silver vanes. The rings and the
    wisp are separate parts, so the engine can turn and float them."""
    start()
    lathe(0,0,[(0,.48),(.12,.48),(.14,.42),(.24,.42),(.26,.34),(.36,.34)],1,8)
    for k in range(8):
        a=2*pi*(k+.5)/8
        if k%2==0:
            j=len(verts)
            diamond(0,-.39,.18,.035)
            rotate(j,'Z',a+pi/2,(0,0,0))
    for k in range(3):
        a=2*pi*k/3+pi/2
        prof=[]
        for i in range(9):
            t=i/8
            # Swept out like a crescent, then back in towards the finial.
            r=.26+.22*sin(t*pi*.95)-.1*t
            prof.append((r,.36+1.3*t))
        rings=[]
        for r,z in prof:
            w=.07*(1-.6*abs(z-1.0)/1.0)+.02
            c,s=cos(a),sin(a)
            rings.append([(r*c-w*s, r*s+w*c, z),(r*c+w*s,r*s-w*c,z),((r+.05)*c+w*s,(r+.05)*s-w*c,z),((r+.05)*c-w*s,(r+.05)*s+w*c,z)])
        loft(rings,3)
        # A silver diamond on each vane and a pointed finial at its tip.
        r,z=prof[3]
        lathe((r+.03)*cos(a),(r+.03)*sin(a),[(z-.06,.008),(z,.04),(z+.06,.008)],2,4)
        r,z=prof[-1]
        lathe(r*cos(a),r*sin(a),[(z,.03),(z+.12,.008)],3,4)
    # The axle the rings turn on.
    tube([(0,0,.36),(0,0,1.62)],.018,4,6)
    lathe(0,0,[(1.62,.03),(1.7,.05),(1.8,.008)],3,4)
    return finish('Soul lantern')

def armillary():
    """Three silver rings round the wisp, centred on the axle at height 1.0."""
    start()
    for tilt,r in ((0,.3),(1.05,.27),(-1.05,.24)):
        pts=[]
        for k in range(16):
            t=2*pi*k/16
            u,v,w=r*cos(t),r*sin(t),0.
            # Tilt about the X axis, then lift to the ring centre.
            pts.append((u,v*cos(tilt)-w*sin(tilt),1.0+v*sin(tilt)+w*cos(tilt)))
        tube(pts,.016,3,5,closed=True)
    tube([(-.32,0,1.0),(.32,0,1.0)],.012,4,4)
    return finish('Armillary rings')

def wisp():
    """The levitating pearl-white wisp, centred at height 1.0."""
    start()
    lathe(0,0,[(.84,.025),(.86,.09),(1.0,.155),(1.14,.09),(1.16,.025)],6,10)
    for k in range(3):
        a=2*pi*k/3
        pts=[(.13*cos(a+t*2.2)*(1-t*.5),.13*sin(a+t*2.2)*(1-t*.5),1.0-.05*k+.28*t-.14) for t in [i/8 for i in range(9)]]
        tube(pts,.02,15,4)
    return finish('Wisp')

def bier():
    """A long ceremonial stone bier with a folded pearl shroud."""
    start()
    for s in (-1,1):
        block(s*.6,0,0,.24,.48,.08,1,.02)
        block(s*.6,0,.08,.18,.4,.22,0,.02)
        bowtie(s*.6,-.205,.2,.04)
    # The engine sorts prop triangles without a depth buffer, so nothing
    # lies flush on a hidden face: the shroud is the top course itself.
    block(0,0,.3,1.4,.5,.08,1,.02)
    block(0,0,.38,1.3,.46,.1,7,.02)
    tube([(-.55,-.12,.485),(.45,-.1,.49)],.025,7,6)
    tube([(-.5,.1,.485),(.5,.12,.485)],.02,7,6)
    # The shroud's point hangs down the front, clear of the stone.
    plate(.1,-.255,.2,[(-.32,.28),(.32,.28),(.32,.06),(0,-.08),(-.32,.06)],.02,7)
    plate(.1,-.278,.24,[(-.26,.2),(.26,.2),(.26,.05),(0,-.05),(-.26,.05)],.005,8)
    diamond(.1,-.283,.14,.035)
    return finish('Bier')

def soul_urn():
    """A tall faceted blue glass soul urn with a silver stopper on a plinth."""
    start()
    lathe(0,0,[(0,.2),(.08,.2),(.1,.16)],1,6)
    lathe(0,0,[(.1,.1),(.18,.16),(.5,.18),(.68,.11),(.74,.07)],8,6)
    for z in (.18,.6):
        lathe(0,0,[(z,.17 if z<.3 else .16),(z+.03,.17 if z<.3 else .16)],3,6)
    diamond(0,-.19,.4,.04)
    lathe(0,0,[(.74,.08),(.79,.08),(.82,.04)],3,8)
    lathe(0,0,[(.82,.035),(.9,.06),(.98,.008)],3,4)
    return finish('Soul urn')

def candles():
    """A cluster of small white candles on an octagonal slate stand."""
    start()
    lathe(0,0,[(0,.2),(.06,.2),(.08,.17)],13,8)
    diamond(0,-.19,.04,.025)
    for x,y,h,r in ((.02,.04,.42,.055),(-.08,-.04,.3,.05),(.09,-.06,.24,.045),(-.04,.09,.2,.04)):
        lathe(x,y,[(.08,r+.01),(.12,r),(.08+h,r),(.09+h,r*.7)],11,8)
        lathe(x,y,[(.09+h,.012),(.12+h,.022),(.17+h,.008)],12,4)
        tube([(x+r,y,.08+h),(x+r+.005,y,.02+h*.6)],.012,11,4)
    lathe(0,0,[(.08,.14),(.1,.12)],11,8)
    return finish('Candles')

parts=(spirit_wall(),spirit_low(),lantern(),armillary(),wisp(),bier(),soul_urn(),candles())
import bmesh
for ob in parts:
    bm=bmesh.new(); bm.from_mesh(ob.data)
    bmesh.ops.recalc_face_normals(bm,faces=bm.faces)
    bm.to_mesh(ob.data); bm.free()
export=runpy.run_path(str(root/'tools/room_static.py'))['export']
export(out/'mesh/nexus-spirit.dat',b'KNSPIR01',[ob.name for ob in parts],256*1024)
start()
block(0,0,-.12,3,3,.12,0,0)
tiles=[finish(name,studio(name)) for name in ('rhombi','border','moon')]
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

wall,low,lamp,rings,soul,slab,vessel,lights=parts
place(wall,-3,4.43); place(wall,0,4.43); place(wall,3,4.43)
for x in (-3,0,3):
    place(tiles[1],x,3,a=pi)
place(tiles[0],-3,0); place(tiles[2],0,0); place(tiles[1],3,0,a=pi/2)
place(lamp,0,0); place(rings,0,0,a=.4); place(soul,0,0)
place(slab,-3,3.95); place(vessel,3,3.95); place(lights,4.2,3.9); place(vessel,-1.3,3.95)
for x,y,z,p,c in [(-3,-4,7,1300,(.85,.9,1.)),(4,4,6,900,(.75,.8,1.))]:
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
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Spirit.blend'))
bpy.ops.render.render(write_still=True)
