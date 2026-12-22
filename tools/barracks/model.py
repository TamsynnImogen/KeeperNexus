"""The muster hall. One Blender unit is one navigable subtile."""
from pathlib import Path
from math import pi, sin, cos
from mathutils import Vector
import bpy
import random
import runpy

root = Path(__file__).resolve().parents[2]
out = root/'art/barracks'
(out/'mesh').mkdir(parents=True,exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = 'CYCLES'
scene.cycles.samples = 12
scene.cycles.max_bounces = 3
scene.world = bpy.data.worlds.new('Muster')
scene.world.color = (.095,.119,.18)
rng = random.Random(4013)
# tools/barracks/build.sh writes the maps and PhotoCraft finishes the base colour first.
studio = runpy.run_path(str(root/'tools/room_pbr.py'),init_globals={'room':'barracks','seed':4012})['studio_material']
hardware = studio('armoury')
glow = hardware.copy()
geometry = runpy.run_path(str(root/'tools/room_geometry.py'),
    init_globals=dict(scene=scene,hardware=hardware,glow=glow,wall_names=('Muster wall','Low course')))
for key in ('verts','face','loft','block','turn','lathe','tube','finish','rotate','boss','emblem','start'):
    globals()[key] = geometry[key]

# Atlas slots: basalt 0 and 1, pale stone 2, iron plate 3, timber 4, birch 5,
# leather 6, ochre cloth 7, steel 8, brass 9, owner colour 10, forged iron 11,
# map terrain 12, mountains 13, river 14 and black wool 15.

def plate(x,y,z,outline,depth,m,scale=1.):
    """Extrude an anticlockwise outline in the wall plane towards -Y."""
    loft([[(x+u*scale,y-t,z+v*scale) for u,v in outline] for t in (0,depth)],m)

def bowtie(x,y,z,r,m=9):
    # Brass butterfly key across a joint, facing -Y.
    plate(x,y,z,[(-r,-.62*r),(0,-.2*r),(r,-.62*r),(r,.62*r),(0,.2*r),(-r,.62*r)],.03,m)

def finial(x,y,z,s,m=9):
    j=len(verts)
    lathe(0,0,[(0,.042),(.045,.052),(.07,.03),(.17,.013)],m,6)
    rotate(j,'Y',s*pi/2,(x,y,z))

def spear(x,y,base,top,r=.026,m=4):
    lathe(x,y,[(base-.04,r*1.25),(base+.05,r*1.3)],9,6)
    tube([(x,y,base),(x,y,top)],r,m,6)
    lathe(x,y,[(top-.06,r*1.35),(top+.04,r*1.4)],9,6)
    lathe(x,y,[(top+.02,r*1.1),(top+.11,r*2.6),(top+.43,.012)],8,4)

BANNER=[(-.34,1.63),(-.34,0),(0,.37),(.34,0),(.34,1.63)]
def banner(x,y,z,scale=1.,both=False):
    plate(x,y+.012,z,[(u*1.12,v*1.03-.025) for u,v in BANNER],.02,15,scale)
    plate(x,y,z,BANNER,.03,7,scale)
    emblem(x,y-.034,z+1.0*scale,.2*scale,10)
    for i in range(3):
        block(x,y-.03,z+(1.47-.06*i)*scale,.68*scale,.012,.012,15,0)
    if both:
        plate(x,y+.032,z,BANNER,.02,7,scale)
        j=len(verts)
        emblem(0,-.034,0,.2*scale,10)
        turn(j,pi)
        for k in range(j,len(verts)):
            u,v,w=verts[k]
            verts[k]=(x+u,y-.002+v,z+1.0*scale+w)

def courses(x0,x1,z0,rows,h,y=-.03,d=.17,w=.51):
    for k in range(rows):
        z=z0+k*h
        cut=[x0]+[x0+(k%2)*w/2+w*i for i in range(1,int((x1-x0)/w)+2)]
        cut=sorted(set(min(max(c,x0),x1) for c in cut))+[x1]
        cut=sorted(set(cut))
        for i,(a,b) in enumerate(zip(cut,cut[1:])):
            if b-a<.05:continue
            block((a+b)/2,y-.01*rng.random(),z,b-a-.022,d,h-.022,0 if rng.random()<.62 else 1,.032)

def wall():
    start()
    block(0,.09,0,2.99,.24,3.93,0)
    courses(-1.03,1.03,.36,6,.49)
    for i in range(5):
        block((i-2)*.598,-.075,0,.59,.4,.37,1 if i%2 else 0,.034)
        block((i-2)*.598,-.115,3.42,.59,.5,.51,1 if i%2==0 else 0,.058)
    for s in (-1,1):
        x=s*1.27
        for k in range(4):
            block(x,-.1,.36+k*.765,.45,.42,.757,k%2,.04)
        for z in (.82,2.86):
            block(x,-.305,z-.17,.3,.03,.34,3,.012)
            boss(x,-.33,z,.086,8,.055,8)
            for u in (-.11,.11):
                for v in (-.12,.12):
                    boss(x+u,-.33,z+v,.018,9,.014,4)
        bowtie(x,-.31,1.84,.085)
        bowtie(x+s*-.245,-.12,1.11,.06)
        # Spears in a forged rack on each side of the standard.
        cx=s*.67
        for i in (-1,0,1):
            spear(cx+.145*i,-.29,.44,2.6)
        for z in (.48,1.2):
            block(cx,-.2,z,.54,.13,.15,11,.02)
            block(cx,-.27,z+.02,.1,.03,.11,9,.008)
        for u in (-.25,.25):
            block(cx+u,-.12,1.2,.05,.18,.15,11,.01)
        emblem(cx,-.29,1.275,.07,9)
    # Standard rod, brackets and the forked company banner.
    tube([(-.5,-.3,3.1),(.5,-.3,3.1)],.03,9,8)
    for s in (-1,1):
        finial(s*.5,-.3,3.1,s)
        block(s*.38,-.16,3.04,.07,.3,.12,11,.012)
        lathe(s*.38,-.3,[(3.05,.045),(3.15,.045)],11,6)
    banner(0,-.27,1.42)
    emblem(0,-.37,3.67,.14,10)
    return finish('Muster wall')

def low_wall():
    start()
    for i in range(5):
        block((i-2)*.598,-.08,0,.59,.4,.61,0 if i%2 else 1,.034)
        block((i-2)*.598,-.115,.59,.592,.46,.37,1 if i%2 else 0,.045)
    for s in (-1,1):
        bowtie(s*.598,-.29,.3,.06)
    emblem(0,-.355,.6,.2,10)
    return finish('Low course')

def pier():
    start()
    for i in range(5):
        block(0,0,i*.79,.73,.73,.785,i%2,.045)
    for z in (0,3.47):
        block(0,0,z,.9,.9,.47 if z else .5,1,.064)
    for i in range(4):
        j=len(verts)
        block(0,-.375,.95,.32,.025,.32,3,.01)
        boss(0,-.4,1.11,.08,8,.05,8)
        block(0,-.375,2.72,.32,.025,.32,3,.01)
        boss(0,-.4,2.88,.08,8,.05,8)
        bowtie(0,-.37,2.0,.075)
        emblem(0,-.453,3.72,.13,10)
        turn(j,i*pi/2)
    return finish('Basalt pier')

def command_table():
    start()
    corners=[pi/6+k*pi/3 for k in range(6)]
    def ring(r,z):
        return [(r*cos(a),r*sin(a),z) for a in corners]
    for k,a in enumerate(corners):
        x,y=.74*cos(a),.74*sin(a)
        j=len(verts)
        block(0,0,0,.25,.25,.1,9,.025)
        block(0,0,.08,.17,.17,.56,4,.025)
        block(0,0,.6,.23,.23,.05,9,.01)
        turn(j,a,x,y)
        b=corners[(k+1)%6]
        tube([(x,y,.22),(.74*cos(b),.74*sin(b),.22)],.035,4,4)
    loft([ring(.8,.6),ring(.8,.66),ring(.86,.68)],4)
    loft([ring(.94,.68),ring(.97,.73),ring(.97,.83),ring(.93,.86)],4)
    loft([ring(.83,.84),ring(.83,.875)],12)
    tube([(.9*cos(a),.9*sin(a),.875) for a in corners],.05,4,4,True)
    for a in corners:
        j=len(verts)
        block(0,0,.66,.16,.16,.24,9,.026)
        boss(0,-.085,.79,.028,8,.018,5)
        turn(j,a+pi/2,.9*cos(a),.9*sin(a))
    # A shield plaque on every face of the apron.
    for k in range(6):
        j=len(verts)
        plate(0,0,.27,[(-.15,.36),(-.16,.2),(0,0),(.16,.2),(.15,.36),(0,.4)],.03,11,.82)
        plate(0,-.022,.29,[(-.15,.36),(-.16,.2),(0,0),(.16,.2),(.15,.36),(0,.4)],.02,15,.7)
        emblem(0,-.045,.47,.07,10)
        turn(j,k*pi/3+pi/2,.715*cos(k*pi/3),.715*sin(k*pi/3))
    # Unlettered relief terrain: ridges, a river and three little flags.
    peaks=[(-.42,.22,.17,.13),(-.28,.38,.12,.1),(-.12,.47,.15,.12),(.2,.43,.1,.09),
           (.43,.12,.13,.11),(.3,-.36,.09,.08),(-.48,-.18,.1,.09),(.05,.2,.07,.07)]
    for x,y,h,r in peaks:
        lathe(x,y,[(.87,r),(.87+.45*h,.55*r),(.87+h,.012)],13,5)
    lathe(-.1,-.2,[(.87,.2),(.9,.17),(.91,.05)],12,7)
    tube([(-.82,.06,.876),(-.5,-.04,.876),(-.2,.05,.876),(.06,-.12,.876),
          (.34,-.06,.876),(.58,-.28,.876),(.8,-.3,.876)],.024,14,4)
    for x,y,a in ((-.3,-.12,.4),(.25,.18,2.),(.36,-.5,-.6)):
        j=len(verts)
        tube([(0,0,.87),(0,0,1.1)],.011,4,4)
        plate(0,.01,0,[(0,1.1),(0,.99),(.13,1.05)],.02,7)
        turn(j,a,x,y)
    # Keep the corner caps inside the centre subtile and its four neighbours.
    for i,(u,v,w) in enumerate(verts):
        verts[i]=(.86*u,.86*v,w)
    return finish('Command table')

def standard():
    start()
    lathe(0,0,[(0,.43),(.1,.43),(.14,.36),(.29,.31),(.33,.24),(.44,.15)],0,8)
    lathe(0,0,[(.09,.44),(.145,.44),(.16,.4)],9,8)
    lathe(0,0,[(.3,.32),(.335,.32)],9,8)
    for i in range(4):
        j=len(verts)
        emblem(0,0,0,.07,10)
        rotate(j,'X',-.36,(0,-.338,.205))
        turn(j,i*pi/2)
    lathe(0,0,[(.43,.06),(.47,.05),(2.62,.04)],4,8)
    for z in (.55,1.0,2.18):
        lathe(0,0,[(z,.054),(z+.06,.054)],9,8)
    tube([(-.29,0,2.4),(.29,0,2.4)],.026,9,8)
    for s in (-1,1):finial(s*.29,0,2.4,s)
    lathe(0,0,[(2.6,.055),(2.66,.075),(2.72,.04),(2.76,.064),(2.98,.013)],9,4)
    banner(0,-.045,.8,.88,True)
    return finish('Standard')

KITE=[(-.19,.92),(-.21,.62),(0,.12),(.21,.62),(.19,.92),(0,.98)]
def kite(x,y,z,s=1.,lean=-.17):
    j=len(verts)
    plate(0,0,0,[(u*1.12,(v-.55)*1.08+.55) for u,v in KITE],.045,11,s)
    plate(0,-.045,0,KITE,.03,7,s)
    emblem(0,-.078,.57*s,.12*s,10)
    for v in (.83,.3):
        boss(0,-.075,v*s,.022,8,.016,5)
    rotate(j,'X',lean)
    for i in range(j,len(verts)):
        u,v,w=verts[i]
        verts[i]=(x+u,y+v,z+w)

def rack():
    start()
    for s in (-1,1):
        x=s*.66
        block(x,-.04,0,.26,.46,.09,11,.02)
        block(x,0,.08,.14,.14,1.48,4,.02)
        lathe(x,0,[(1.55,.11),(1.6,.1),(1.75,.016)],9,4)
        block(x,-.077,1.3,.17,.03,.17,3,.007)
        boss(x,-.087,1.385,.03,8,.02,5)
        tube([(x,-.03,1.12),(x,-.37,.05)],.034,4,5)
        block(x,-.36,0,.13,.12,.07,9,.015)
    block(0,0,1.32,1.3,.1,.12,4,.02)
    block(0,0,.2,1.3,.12,.1,4,.02)
    block(0,-.054,1.3,.15,.04,.16,11,.01)
    emblem(0,-.08,1.38,.075,9)
    for i in range(5):
        x=(i-2)*.25
        spear(x,.0,.12,1.64,.021)
    for x in (-.42,0,.42):
        kite(x,-.14,.12)
    return finish('Spear rack')

def chest():
    start()
    for s in (-1,1):
        for t in (-1,1):
            block(.38*s,.23*t,0,.14,.14,.09,11,.02)
    for k in range(3):
        block(0,0,.08+k*.155,.88,.56,.155,5 if k%2 else 6,.025)
    block(0,0,.545,.93,.61,.11,4,.035)
    for x in (-.31,.31):
        block(x,0,.07,.065,.6,.59,11,.012)
        block(x,0,.62,.065,.625,.04,11,.01)
    for s in (-1,1):
        for t in (-1,1):
            for z in (.08,.5):
                block(.44*s,.27*t,z,.1,.1,.11 if z<.3 else .16,9,.014)
        tube([(s*.465,-.12*cos(i*pi/7),.43-.11*sin(i*pi/7)) for i in range(8)],.015,9,5)
    kite(0,-.285,.14,.42,0.)
    block(.02,0,.65,.68,.43,.09,15,.035)
    block(.02,0,.735,.64,.41,.08,7,.035)
    block(.02,0,.735,.12,.418,.082,15,.012)
    block(.24,-.1,.81,.12,.06,.02,9,.006)
    emblem(-.18,-.208,.775,.032,10)
    return finish('Kit chest')

muster=wall()
low=low_wall()
post=pier()
table=command_table()
flag=standard()
spears=rack()
kit=chest()
parts=(muster,low,post,table,flag,spears,kit)
export=runpy.run_path(str(root/'tools/room_static.py'))['export']
export(out/'mesh/nexus-barracks.dat',b'KNBARR01',[ob.name for ob in parts],384*1024)
start()
block(0,0,-.12,3,3,.12,0,0)
tiles=[finish(name,studio(name)) for name in ('slate','parade','sunburst')]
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
    place(muster,x,4.43)
    place(tiles[0],x,3)
place(tiles[1],-3,0)
place(tiles[2],0,0)
place(tiles[1],3,0,a=pi/2)
place(table,0,0)
place(spears,-3,3.62)
place(kit,3,3.7)
place(flag,-2.3,-.6)
place(flag,2.2,-.6)
for s in (-1,1):place(post,s*4.42,4.453)
for x,y,z,p,c in [(-3,-4,7,1420,(1,.79,.6)),(4,4,6,990,(.52,.68,1)),(0,-1,2.6,30,(1,.72,.4))]:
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
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Barracks.blend'))
bpy.ops.render.render(write_still=True)
