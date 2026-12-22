"""The graveyard. One Blender unit is one navigable subtile."""
from pathlib import Path
from math import pi, sin, cos
from mathutils import Vector
import bpy
import random
import runpy

root = Path(__file__).resolve().parents[2]
out = root/'art/graveyard'
(out/'mesh').mkdir(parents=True,exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = 'CYCLES'
scene.cycles.samples = 12
scene.cycles.max_bounces = 3
scene.world = bpy.data.worlds.new('Vigil')
scene.world.color = (.095,.119,.18)
rng = random.Random(3408)
studio = runpy.run_path(str(root/'tools/graveyard/materials.py'))['studio_material']
hardware = studio('masonry')
glow = hardware.copy()
glass = glow.node_tree.nodes.get('Principled BSDF')
glass.inputs['Emission Color'].default_value = (1,.25,.02,1)
glass.inputs['Emission Strength'].default_value = 2.1
geometry = runpy.run_path(str(root/'tools/room_geometry.py'),
    init_globals=dict(scene=scene,hardware=hardware,glow=glow,wall_names=('Grave wall','Low course')))
for key in ('verts','face','loft','block','turn','lathe','tube','finish','rotate','boss','emblem','start'):
    globals()[key] = geometry[key]

# Keep adjacent faces continuous across the mouldings and wing ridges.
def finish(name, material=None):
    ob=geometry['finish'](name,material)
    if material is None:
        for poly,slot in zip(ob.data.polygons,geometry['slots']):
            for loop,vi in zip(poly.loop_indices,poly.vertices):
                x,y,z=verts[vi]
                u=.5+.215*x+.063*y
                v=.12+.181*z+.066*y
                ob.data.uv_layers.active.data[loop].uv=((slot%4+u)/4,(3-slot//4+v)/4)
    return ob

def moth(x,y,z,r):
    # Paired faceted wings and a tapered, segmented body in relief.
    for s in (-1,1):
        for profile in (((.04,0),(.35,.27),(.81,.35),(.95,.28),(.72,.015),(.35,-.102)),
                        ((.06,-.036),(.63,.027),(.56,-.184),(.287,-.358),(.094,-.212))):
            pts=[(x+s*u*r,y,z+v*r) for u,v in profile]
            if s>0:pts.reverse()
            j=len(verts)
            verts.extend(pts)
            verts.append((x+s*r*.33,y-.178*r,z+(.084 if len(pts)==6 else -.16)*r))
            for k in range(len(pts)):
                face((j+k,j+(k+1)%len(pts),j+len(pts)),3 if k%3 else 2)
    lathe(x,y-.055*r,[(z+r*h,w*r) for h,w in ((-.53,.04),(-.14,.123),(.062,.139),(.267,.068))],3,7)
    boss(x,y-.049*r,z+.253*r,.128*r,11,.082*r,7)
    for s in (-1,1):
        tube([(x,y,z+.297*r),(x+.17*s*r,y,z+.514*r)],.027*r,8,4)

def crown(x,y,z,r,m=1):
    # Segment the pointed arch into individual voussoirs.
    for s in (-1,1):
        def at(i):
            a=i*pi/15
            return (x+s*r*(2*cos(a)-1),y,z+r*1.75*sin(a))
        tube([at(i) for i in range(6)],.135*r,m,6)
        tube([(a,b-.092*r,c) for a,b,c in (at(i) for i in range(6))],.042*r,2,5)
    block(x,y-.04,z+1.43*r,.30*r,.36*r,.301*r,m,.023*r)

def lancet(x,y,z,w,h,depth,m):
    def ring(width,lift):
        return [(x+a*width,y+b*depth,z+lift) for a,b in ((-1,-1),(1,-1),(1,1),(-1,1))]
    loft([ring(w,0),ring(w,h),ring(.88*w,h+.61*w),ring(.49*w,h+1.101*w),ring(.06*w,h+1.45*w)],m)

def candle(x,y,z,h,r):
    lathe(x,y,[(z,r),(z+h*.9,r),(z+h,r*.87)],13,7)
    lathe(x,y,[(z+h,.31*r),(z+h+.043,.608*r),(z+h+.155,.093*r)],14,6)

def moss(x,y,z,r):
    for i in range(6):
        a=rng.random()*2*pi
        u,v=x+r*.61*cos(a),y+r*.51*sin(a)
        k=r*rng.uniform(.32,.64)
        lathe(u,v,[(z,k),(z+.37*k,k*.94),(z+k*.78,.26*k)],4+i%2,5)

def flowers(x,y,z):
    moss(x,y,z,.118)
    for i in range(3):
        u=x+.054*cos(i*2.1)
        v=y+.053*sin(i*2.1)
        h=z+.129+i*.044
        tube([(x,y,z),(u,v,h)],.012,5,4)
        for k in range(5):
            a=k*2*pi/5
            lathe(u+.032*cos(a),v+.032*sin(a),[(h-.023,.02),(h,.028),(h+.024,.015)],3,4)
        lathe(u,v,[(h,.025),(h+.037,.013)],11,5)

start()
block(0,.081,0,2.99,.228,3.925,0)
for i in range(5):
    x=(i-2)*.597
    block(x,-.164,0,.59,.399,.37,0,.028)
    block(x,-.173,3.596,.586,.459,.386,1,.052)
for i in range(3):
    x=(i-1)*1.24
    for k in range(5):
        block(x,-.165,.36+k*.65,.456 if i!=1 else .269,.41,.647,1 if k%2 else 0,.025)
    emblem(x,-.378,3.19,.173,10)
for s in (-1,1):
    x=.622*s
    lancet(x,-.108,.38,.532,1.708,.129,1)
    for sign in (-1,1):
        block(x+sign*.477,-.286,.72,.123,.208,1.551,0,.02)
        block(x+sign*.477,-.318,2.215,.194,.239,.121,1,.017)
    crown(x,-.274,2.24,.478)
    crown(x,-.192,2.04,.37,0)
    moth(x,-.238,1.874,.387)
    emblem(x,-.242,1.203,.167,2)
    block(x,-.364,.608,.935,.631,.166,2,.032)
    for k in range(3):
        candle(x+s*(.098+.115*k),-.512-.091*(k%2),.774,(.232,.381,.305)[k],.072)
    moss(s*1.137,-.354,.014,.214)
    moss(.96*s,-.204,3.526,.147)
# A root descending from one cap, with a second fork across the lower course.
tube([(-1.37,-.412,3.83),(-1.16,-.411,3.42),(-1.219,-.429,3.063),
      (-1.38,-.418,2.72),(-1.24,-.42,1.94),(-1.33,-.452,1.033),(-1.18,-.431,.37),
      (-.81,-.476,.126),(-.47,-.458,.087)],.055,6,6)
tube([(-1.19,-.426,3.29),(-.93,-.372,3.14),(-.82,-.342,2.85)],.033,7,5)
moth(0,-.21,3.472,.296)
wall=finish('Grave wall')

start()
for i in range(-2,3):
    block(i*.596,-.11,0,.588,.396,.607,0)
    block(i*.596,-.144,.59,.592,.421,.385,1,.039)
for s in (-1,1):
    moss(s*.71,-.346,.089,.187)
emblem(0,-.367,.553,.27,10)
low=finish('Low course')

start()
for i in range(5):block(0,0,i*.797,.73,.73,.79,i%2,.043)
for z in (.0,3.48):
    block(0,0,z,.914,.914,.492,1,.066)
for i in range(4):
    j=len(verts)
    emblem(0,-.371,2.756,.277,10)
    turn(j,i*pi/2)
pier=finish('Weathered pier')

def tablet(broken=False):
    start()
    block(0,0,.0,.948,.612,.171,1,.034)
    block(0,0,.163,.859,.524,.12,2,.026)
    j=len(verts)
    if broken:
        block(0,0,.219,.716,.288,.763,1,.052)
        block(-.119,0,.941,.469,.271,.154,2,.036)
    else:
        lancet(0,0,.228,.351,.84,.135,2)
        crown(0,-.132,1.065,.336,1)
    moth(0,-.146,.701 if broken else .979,.311)
    emblem(0,-.147,.424 if broken else .527,.134,10)
    rotate(j,'Y',-.108 if broken else .044)
    moss(.271,-.175,.164,.126)
    flowers(-.279,-.221,.169)
    return finish('Fractured stone' if broken else 'Moth stone')
stone=tablet()
broken=tablet(True)

start()
block(0,0,0,.967,2.38,.169,0)
block(0,0,.146,.833,2.204,.694,1)
for s in (-1,1):
    for end in (-1,1):
        block(.351*s,.953*end,.124,.251,.328,.715,2,.025)
    for u in (-.622,0,.622):
        j=len(verts)
        lancet(0,0,.198,.245,.241,.027,0)
        crown(0,-.039,.439,.231,2)
        turn(j,s*pi/2,s*.42,u)
    j=len(verts)
    emblem(0,-1.115,.456,.19,10)
    turn(j,0 if s==1 else pi)
block(0,0,.81,.969,2.333,.202,2,.047)
block(0,0,1.006,.818,2.147,.123,1,.037)
j=len(verts)
moth(0,0,0,.374)
rotate(j,'X',-pi/2,(0,0,1.142))
moss(.24,.872,1.115,.124)
flowers(-.282,-1.182,0)
# The grave must stay inside one subtile across its short axis.
for i,(u,v,h) in enumerate(verts):
    verts[i]=(.91*u,v,max(0,h))
tomb=finish('Chest tomb')

start()
block(0,0,.086,2.52,.107,.144,8,.014)
block(0,0,1.078,2.52,.107,.086,8,.014)
for i in range(-2,3):
    x=i*.411
    block(x,0,.017,.063,.065,1.165,8,.011)
    lathe(x,0,[(1.15,.051),(1.197,.099),(1.409,.013)],8,5)
    if i!=2:
        tube([(x,0,.806),(x+.052,0,.921),(x+.205,0,1.073),
              (x+.358,0,.921),(x+.411,0,.806)],.029,8,5)
for s in (-1,1):
    x=s*1.202
    block(x,0,0,.551,.549,.21,0)
    block(x,0,.18,.372,.385,1.076,1)
    block(x,0,1.243,.476,.493,.186,2)
    lathe(x,0,[(1.418,.084),(1.554,.172),(1.734,.015)],9,4)
    emblem(x,-.197,.802,.149,10)
    moss(x,-.179,.157,.129)
fence=finish('Iron rail')

start()
block(0,0,0,2.731,2.71,.168,1,.048)
block(0,0,.157,2.494,2.425,.209,2,.045)
block(0,.025,.344,2.132,2.044,1.81,0)
block(0,0,2.08,2.421,2.307,.201,1,.042)
loft([[(x*w,y*1.094,z) for x,y in ((-1,-1),(1,-1),(1,1),(-1,1))]
      for z,w in ((2.184,1.174),(3.205,.046))],0)
for s in (-1,1):
    for i in range(5):
        for k in range(3):
            j=len(verts)
            block(0,(i-2)*.502,0,.602,.488,.136,1 if (i+k)%3 else 0,.026)
            rotate(j,'Y',.715*s,((.211+.414*k)*s,0,3.058-.353*k))
    for t in (-1,1):
        tube([(s*1.306,t*1.192,2.174),(0,t*1.192,3.341)],.111,2,6)
for i in range(-2,3):block(0,.514*i,3.196,.257,.5,.184,1)
vault=finish('Mausoleum')

# Reuse one side and doorway on the opposite side of the building.
start()
s=1
for t in (-1,1):
    x,y=.928*s,.858*t
    block(x,y,.309,.473,.51,.381,1)
    block(x,y,.662,.365,.39,1.268,2,.031)
    block(x,y,1.839,.468,.487,.272,1)
    j=len(verts)
    emblem(0,-.213,1.328,.151,10)
    turn(j,0 if t<0 else pi,x,y)
for k in (-1,1):
    j=len(verts)
    lancet(0,0,.453,.33,.81,.073,1)
    crown(0,-.066,1.261,.317)
    moth(0,-.081,1.246,.226)
    turn(j,s*pi/2,1.066*s,k*.381)
# Split oak doors with brass ring handles.
j=len(verts)
lancet(0,0,.326,.608,1.047,.082,6)
for i in range(-3,3):
    x=(i+.5)*.185
    block(x,-.099,.351,.172,.065,1.783-abs(x)*.987,7,.014)
crown(0,-.165,1.375,.647,2)
moth(0,-.15,1.664,.424)
for k in (-1,1):
    boss(k*.204,-.132,1.156,.078,9,.118,8)
    tube([(k*.204+.116*cos(i*pi/7),-.231,1.033+.137*sin(i*pi/7))
          for i in range(14)],.029,9,6,True)
    block(k*.647,-.143,.375,.142,.222,1.066,2,.021)
turn(j,0 if s==1 else pi,0,-s*1.017)
moss(s*.949,-1.017,.347,.229)
flowers(s*.77,-1.172,.358)
candle(s*.937,-1.198,.671,.324,.077)
candle(s*1.053,-1.19,.671,.213,.068)
facade=finish('Oak doors and buttresses')
parts=(wall,low,pier,stone,broken,tomb,fence,vault,facade)
export=runpy.run_path(str(root/'tools/room_static.py'))['export']
export(out/'mesh/nexus-graveyard.dat',b'KNGRAV01',[ob.name for ob in parts],384*1024)
start()
block(0,0,-.12,3,3,.12,0,0)
tiles=[finish(name,studio(name)) for name in ('loam','plot','ledger')]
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
    place(wall,x,4.43)
    place(tiles[0],x,3)
    place(tiles[1 if not x else 2],x,0)
place(vault,0,1.538)
place(facade,0,1.538)
place(facade,0,1.538,a=pi)
place(stone,-2.926,.61)
place(broken,2.98,2.43)
place(tomb,2.98,-.093)
place(fence,-3.01,-1.062)
for s in (-1,1):place(pier,s*4.42,4.453)
for x,y,z,p,c in [(-3,-4,7,1420,(1,.761,.56)),(4,4,6,990,(.52,.68,1)),
                  (2.2,.1,1.42,5,(1,.45,.14)),(-2.2,.1,1.42,5,(1,.45,.14)),(0,2.04,1.11,9,(1,.44,.08))]:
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
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Graveyard.blend'))
bpy.ops.render.render(write_still=True)
