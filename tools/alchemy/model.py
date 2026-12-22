"""The alchemy lab. One Blender unit is one navigable subtile.

Every piece faces -Y (south). The engine turns the bench and the potion rack
so they back onto a wall and face into the room.
"""
from pathlib import Path
from math import pi, sin, cos
from mathutils import Vector
import bpy
import runpy

root = Path(__file__).resolve().parents[2]
out = root/'art/alchemy'
(out/'mesh').mkdir(parents=True,exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = 'CYCLES'
scene.cycles.samples = 12
scene.cycles.max_bounces = 3
scene.world = bpy.data.worlds.new('Lab')
scene.world.color = (.1,.12,.15)
# tools/alchemy/build.sh writes the maps and PhotoCraft finishes the base colour first.
studio = runpy.run_path(str(root/'tools/room_pbr.py'),init_globals={'room':'alchemy','seed':2021})['studio_material']
hardware = studio('glassworks')
glow = hardware.copy()
lamp = glow.node_tree.nodes.get('Principled BSDF')
lamp.inputs['Emission Color'].default_value = (1,.6,.2,1)
lamp.inputs['Emission Strength'].default_value = 5
geometry = runpy.run_path(str(root/'tools/room_geometry.py'),
    init_globals=dict(scene=scene,hardware=hardware,glow=glow,wall_names=()))
for key in ('verts','face','loft','block','turn','lathe','tube','finish','rotate','boss','start'):
    globals()[key] = geometry[key]

# Atlas slots: basalt 0, dark basalt 1, pale stone 2, black iron 3, dark oak 4,
# light oak 5, hammered copper 6, polished copper 7, brass 8, gold 9, owner
# colour 10, chartreuse brew 11, peacock glass 12, coals 13, flame 14 and
# amethyst glass 15.

def plate(x,y,z,outline,depth,m):
    """Extrude an anticlockwise outline in the XZ plane towards -Y."""
    loft([[(x+u,y-t,z+v) for u,v in outline] for t in (0,depth)],m)

def bowtie(x,y,z,r,m=9):
    plate(x,y,z,[(-r,-.62*r),(0,-.2*r),(r,-.62*r),(r,.62*r),(0,.2*r),(-r,.62*r)],.025,m)

def diamond(x,y,z,r):
    """The split gold diamond, facing -Y."""
    plate(x,y,z,[(0,-1.5*r),(r,0),(0,1.5*r),(-r,0)],.03,9)
    plate(x,y-.03,z,[(0,-1.05*r),(.14*r,0),(0,1.05*r),(-.14*r,0)],.012,3)

def squash(j,s,oy):
    for k in range(j,len(verts)):
        u,v,w=verts[k]
        verts[k]=(u,oy+(v-oy)*s,w)

def helix(x,y,z0,z1,rx,ry,turns,r,m,phase=0.):
    steps=int(turns*12)
    nodes=[(x+rx*cos(phase+2*pi*turns*i/steps),y+ry*sin(phase+2*pi*turns*i/steps),
            z0+(z1-z0)*i/steps) for i in range(steps+1)]
    tube(nodes,r,m,6)
    return nodes[0],nodes[-1]

import random
rng=random.Random(2022)
def courses(x0,x1,z0,rows,h,y=-.03,d=.14,w=.5):
    for k in range(rows):
        z=z0+k*h
        cut=sorted(set([x0,x1]+[min(max(x0+(k%2)*w/2+w*i,x0),x1) for i in range(1,int((x1-x0)/w)+2)]))
        for a,b in zip(cut,cut[1:]):
            if b-a<.05: continue
            block((a+b)/2,y-.012*rng.random(),z,b-a-.024,d,h-.024,0 if rng.random()<.6 else 1,.03)

def bottle(x,y,z,m,s=1.):
    lathe(x,y,[(z,.045*s),(z+.06*s,.065*s),(z+.13*s,.06*s),(z+.17*s,.022*s),(z+.22*s,.02*s)],m,8)
    lathe(x,y,[(z+.22*s,.026*s),(z+.26*s,.026*s),(z+.29*s,.01)],9,4)

def lab_wall():
    """Reflux coil, glass reservoir and bottle niche between basalt pilasters."""
    start()
    block(0,.09,0,2.99,.24,3.5,0,.02)
    courses(-1.49,1.49,.32,6,.53)
    for i in range(5):
        block((i-2)*.598,-.06,0,.59,.3,.32,1 if i%2 else 0,.034)
    block(0,-.03,3.5,3.0,.32,.14,1,.03)
    # Pilasters at each end hide the joint between slabs.
    for s in (-1,1):
        for k in range(5):
            block(s*1.27,-.09,k*.656,.45 if k%2 else .4,.42,.65,k%2,.04)
        block(s*1.27,-.11,3.28,.46,.46,.22,1,.04)
        block(s*1.27,-.06,3.64,.44,.4,.2,0,.04)
        diamond(s*1.27,-.3,2.3,.1)
        for z in (.55,1.0):
            bowtie(s*1.27,-.3,z,.065)
    # Reflux coil, with its feed pipe from above and the return along the bottom.
    top,bottom=helix(-.62,-.21,1.1,2.35,.2,.1,4.5,.04,7,phase=pi)
    tube([top,(top[0],-.12,2.75),(-.95,-.12,2.75),(-.95,-.12,3.3)],.035,7,6)
    tube([bottom,(bottom[0],-.12,.8),(0,-.12,.8),(0,-.16,1.0)],.035,7,6)
    for x,z in ((-.95,3.05),(-.62,2.75),(-.62,.8),(-.3,.8)):
        block(x,-.06,z-.06,.08,.08,.12,3,.01)
    # Glass reservoir in a copper cage, with a tap underneath.
    j=len(verts)
    lathe(0,-.16,[(1.25,.17),(2.2,.17)],11,10)
    lathe(0,-.16,[(1.02,.06),(1.08,.14),(1.25,.21),(1.3,.21)],7,10)
    lathe(0,-.16,[(2.16,.21),(2.22,.21),(2.4,.14),(2.5,.06),(2.56,.06)],7,10)
    for z in (1.5,1.95):
        lathe(0,-.16,[(z,.185),(z+.04,.185)],8,10)
    for k in range(4):
        a=pi/4+k*pi/2
        tube([(.19*cos(a),-.16+.19*sin(a),1.28),(.19*cos(a),-.16+.19*sin(a),2.2)],.014,7,4)
    squash(j,.7,-.16)
    tube([(0,-.16,1.02),(0,-.2,.92),(0,-.26,.88)],.025,7,5)
    boss(0,-.18,.98,.05,9,.025,6)
    tube([(0,-.16,2.56),(0,-.13,2.75),(-.3,-.12,2.75)],.03,7,6)
    # Arched bottle niche, with three shelves.
    cx,cz,r=.66,1.95,.36
    arch=[(cx-r,.42),(cx+r,.42)]+[(cx+r*cos(pi*k/8),cz+r*sin(pi*k/8)) for k in range(9)]
    plate(0,-.03,0,arch,.012,1)
    for s in (-1,1):
        for k in range(4):
            block(cx+s*(r+.07),-.12,.4+k*.39,.14 if k%2 else .16,.2,.38,0 if k%2 else 1,.03)
    for k in range(7):
        a=pi*(k+.5)/7
        j=len(verts)
        block(0,-.12,-.07,.15,.2,.16,0 if k!=3 else 1,.03)
        rotate(j,'Y',-(a-pi/2),(0,0,0))
        for i in range(j,len(verts)):
            u,v,w=verts[i]
            verts[i]=(cx+u+r*cos(a)+.07*cos(a)-0,v,cz+w+(r+.07)*sin(a))
    diamond(cx,-.23,cz+r+.07,.06)
    block(cx,-.06,.36,2*r+.3,.2,.08,1,.02)
    for z in (.42,.88,1.34):
        block(cx,-.13,z,2*r,.18,.04,4,.01)
        for i,u in enumerate((-.22,0,.22)):
            bottle(cx+u,-.14,z+.04,(11,12,15)[(i+int(z*3))%3],1.1 if i==1 else .9)
    return finish('Lab wall')

def lab_low():
    start()
    for i in range(5):
        block((i-2)*.598,-.04,0,.59,.34,.62,0 if i%2 else 1,.034)
        block((i-2)*.598,-.05,.6,.592,.34,.16,1,.035)
    for x in (-1.2,0,1.2):
        block(x,-.04,.76,.42,.3,.2,0,.04)
    tube([(-1.45,-.24,.4),(1.45,-.24,.4)],.03,7,6)
    for x in (-.9,-.3,.3,.9):
        block(x,-.22,.33,.06,.06,.14,3,.01)
    diamond(0,-.21,.5,.06)
    return finish('Low lab course')

def cauldron():
    """Hammered copper cauldron on three feet over a bed of coals."""
    start()
    lathe(0,0,[(.18,.2),(.3,.45),(.5,.64),(.75,.7),(.98,.68),(1.15,.6),(1.27,.54),(1.32,.53)],6,12)
    # An open rolled rim: out, over and down inside to below the brew.
    n=12
    loft([[(rr*cos(2*pi*(k+.5)/n),rr*sin(2*pi*(k+.5)/n),z) for k in range(n)]
          for z,rr in ((1.3,.535),(1.36,.6),(1.44,.61),(1.47,.57),(1.44,.52),(1.36,.5))],7,cap=False)
    lathe(0,0,[(1.3,.515),(1.39,.515)],11,12)
    lathe(0,0,[(1.22,.575),(1.27,.555)],8,12)
    for bx,by,br in ((.2,.1,.07),(-.15,.22,.05),(-.05,-.28,.06),(.3,-.15,.04)):
        lathe(bx,by,[(1.38,br*.7),(1.39+br*.5,br),(1.39+br,br*.6)],11,6)
    for k in range(3):
        j=len(verts)
        block(0,.56,.06,.15,.16,.56,6,.03)
        block(0,.6,0,.2,.22,.1,8,.02)
        block(0,.52,.5,.17,.2,.12,7,.02)
        turn(j,k*2*pi/3)
    lathe(0,0,[(0,.32),(.07,.3),(.14,.18),(.18,.06)],13,8)
    for fx,fy,h in ((0,0,.2),(.12,.06,.14),(-.1,.08,.13),(.04,-.12,.15)):
        lathe(fx,fy,[(.08,.06),(.08+h*.6,.04),(.08+h,.008)],14,5)
    diamond(0,-.66,.86,.11)
    # A ladle rests over the rim.
    tube([(.3,-.08,1.3),(.48,-.1,1.56),(.6,-.1,1.52),(.6,-.1,1.15)],.022,7,5)
    lathe(.6,-.1,[(.98,.03),(1.0,.08),(1.1,.09),(1.14,.08)],7,8)
    return finish('Brewing cauldron')

def bench():
    """Laboratory bench with a copper still, a cooling coil and alembics."""
    start()
    for x in (-.95,.95):
        for y in (-.18,.18):
            block(x,y,0,.12,.12,.82,4,.02)
        bowtie(x,-.24,.55,.045)
    for y in (-.17,0,.17):
        block(0,y,.82,2.1,.16,.07,5,.012)
    block(0,-.2,.66,1.88,.04,.14,4,.01)
    block(0,.2,.66,1.88,.04,.14,4,.01)
    block(0,0,.14,1.95,.42,.05,5,.01)
    for i,(h,m) in enumerate(((.3,10),(.34,12),(.27,4),(.33,15),(.29,10))):
        block(-.85+.075*i,.02,.19,.065,.26,h,m,.008)
    block(.1,0,.19,.36,.28,.22,4,.02)
    block(.1,0,.41,.38,.3,.05,5,.01)
    block(.1,-.145,.3,.06,.012,.08,9,0)
    lathe(.62,0,[(.19,.05),(.22,.14),(.27,.17)],7,10)
    # Owner-coloured runner hanging over the front edge.
    block(.5,0,.89,.3,.3,.014,10,0)
    block(.5,-.158,.52,.3,.014,.385,10,0)
    diamond(.5,-.166,.7,.05)
    # Copper still on the left, a gooseneck to the coil, then the flask.
    lathe(-.55,0,[(.89,.16),(.95,.23),(1.12,.255),(1.28,.22),(1.36,.12),(1.48,.06)],6,10)
    lathe(-.55,0,[(1.1,.262),(1.15,.262)],8,10)
    diamond(-.55,-.24,1.13,.05)
    tube([(-.55,0,1.47),(-.55,0,1.72),(-.45,0,1.84),(-.06,0,1.84),(.06,0,1.72),(.06,0,1.6)],.032,7,6)
    top,bottom=helix(.06,0,1.02,1.6,.1,.1,3.5,.024,7)
    block(.06,0,.89,.05,.05,.12,3,.01)
    tube([bottom,(.3,0,1.02),(.44,0,1.38)],.022,7,5)
    lathe(.45,0,[(.89,.06),(.92,.12),(1.0,.18),(1.12,.19),(1.24,.15),(1.3,.06),(1.42,.045),(1.47,.06)],12,10)
    lathe(.45,0,[(.89,.13),(.95,.13)],8,10)
    lathe(-.14,-.04,[(.89,.1),(.96,.1),(1.04,.06),(1.14,.03),(1.22,.03),(1.25,.04)],11,8)
    lathe(.86,0,[(.89,.06),(1.04,.06)],7,8)
    for u in (-.02,.02):
        tube([(.86+u,0,.95),(.86+3*u,0,1.18)],.008,4,4)
    return finish('Alchemy bench')

def rack():
    """A low rack of three potions with cut-crystal stoppers."""
    start()
    for s in (-1,1):
        block(s*.4,0,0,.1,.12,.95,4,.015)
        lathe(s*.4,0,[(.95,.06),(.99,.06),(1.04,.01)],9,4)
        bowtie(s*.4,-.06,.2,.04)
    block(0,0,0,.9,.22,.08,4,.015)
    block(0,0,.25,.8,.2,.05,5,.01)
    block(0,0,.62,.8,.12,.06,4,.012)
    block(0,-.08,.3,.8,.04,.1,4,.01)
    diamond(0,-.1,.35,.035)
    for x,m in ((-.25,11),(0,15),(.25,12)):
        lathe(x,0,[(.3,.04),(.33,.1),(.42,.13),(.52,.11),(.6,.05),(.72,.035),(.75,.05)],m,8)
        lathe(x,0,[(.75,.03),(.79,.055),(.86,.04),(.93,.01)],9,6)
    return finish('Potion rack')

def mortar():
    """A stone mortar and pestle on an octagonal plinth."""
    start()
    lathe(0,0,[(0,.34),(.1,.34),(.14,.28)],0,8)
    for k in range(4):
        j=len(verts)
        bowtie(0,-.3,.05,.035)
        turn(j,k*pi/2)
    lathe(0,0,[(.14,.2),(.2,.29),(.4,.32),(.56,.3),(.66,.31),(.7,.3)],2,8)
    lathe(0,0,[(.7,.235),(.705,.235)],1,8)
    diamond(0,-.31,.42,.06)
    tube([(.0,.04,.55),(-.06,.12,.85),(-.11,.19,1.1)],.055,2,8)
    lathe(-.11,.19,[(1.06,.07),(1.14,.075),(1.2,.04)],2,8)
    return finish('Mortar and pestle')

parts=(lab_wall(),lab_low(),cauldron(),bench(),rack(),mortar())
import bmesh
for ob in parts:
    bm=bmesh.new(); bm.from_mesh(ob.data)
    bmesh.ops.recalc_face_normals(bm,faces=bm.faces)
    bm.to_mesh(ob.data); bm.free()
export=runpy.run_path(str(root/'tools/room_static.py'))['export']
export(out/'mesh/nexus-alchemy.dat',b'KNALCH01',[ob.name for ob in parts],256*1024)
start()
block(0,0,-.12,3,3,.12,0,0)
tiles=[finish(name,studio(name)) for name in ('tiles','drain','grate')]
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

wall,low,pot,table,potions,grinder=parts
for x in (-3,0,3): place(wall,x,4.43)
for x in (-3,0,3):
    place(tiles[1],x,3,a=pi)
place(tiles[1],-3,0,a=-pi/2)
place(tiles[0],0,0)
place(tiles[2],3,0)
place(pot,3,0)
place(table,0,3.82)
place(potions,-3,3.9)
place(grinder,-3,0)
for x,y,z,p,c in [(-3,-4,7,1420,(1,.86,.7)),(4,4,6,990,(.6,.85,.75)),(3,0,1.9,40,(.7,1,.3))]:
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
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Alchemy.blend'))
bpy.ops.render.render(write_still=True)
