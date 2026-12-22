"""The scavenger. One Blender unit is one navigable subtile."""
from pathlib import Path
from math import pi, sin, cos
from mathutils import Vector
import bpy
import random
import runpy

root = Path(__file__).resolve().parents[2]
out = root/'art/scavenger'
(out/'mesh').mkdir(parents=True,exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = 'CYCLES'
scene.cycles.samples = 12
scene.cycles.max_bounces = 3
scene.world = bpy.data.worlds.new('Vesper')
scene.world.color = (.095,.119,.18)
rng = random.Random(9317)
studio = runpy.run_path(str(root/'tools/scavenger/materials.py'))['studio_material']
hardware = studio('resonance')
glow = hardware.copy()
glass = glow.node_tree.nodes.get('Principled BSDF')
glass.inputs['Emission Color'].default_value = (.49,.044,1,1)
glass.inputs['Emission Strength'].default_value = 2.1
geometry = runpy.run_path(str(root/'tools/room_geometry.py'),
    init_globals=dict(scene=scene,hardware=hardware,glow=glow,wall_names=('Sounding wall','Low course')))
for key in ('verts','face','loft','block','turn','lathe','tube','finish','rotate','boss','emblem','start'):
    globals()[key] = geometry[key]

def curl(x,y,z,r,sign=1,material=2):
    points=[]
    for i in range(23):
        a=i*.33
        size=r*(.135+.865*i/22)
        points.append((x+sign*size*sin(a),y,z+size*cos(a)))
    tube(points,.108*r,material,6)

def horn(nodes,radii,n=14):
    # Cross sections normal to the curved centreline, with a rolled bell
    # and a darker, tapered bore. The tube is open at the wide end.
    centres=list(map(Vector,nodes))
    axes=[]
    for i in range(len(centres)):
        t=(centres[min(i+1,len(centres)-1)]-centres[max(i-1,0)]).normalized()
        if not i:axis=t.orthogonal().normalized()
        axis=(axis-t*axis.dot(t)).normalized()
        axes.append((t,axis,t.cross(axis)))
    def ring(i,r,offset=0):
        t,u,v=axes[i]
        return [tuple(centres[i]+offset*t+r*(u*cos(2*pi*k/n)+v*sin(2*pi*k/n))) for k in range(n)]
    loft([ring(i,r) for i,r in enumerate(radii)],9,False)
    r=radii[-1]
    loft([ring(-1,r*.968,-.031),ring(-1,r*1.046),ring(-1,r*1.043,.023),
          ring(-1,r*.939,.031),ring(-1,r*.918,.004)],11,False)
    loft([ring(i,radii[i]*.918) for i in range(len(nodes)-1,1,-1)],8,False)
    # Close the throat with a fan. Small n-gons collapse in integer coordinates.
    j=len(verts)
    verts.extend(ring(2,radii[2]*.92))
    verts.append(tuple(centres[2]-.063*axes[2][0]))
    for k in range(n):
        face([j+k,j+(k+1)%n,j+n],15)
    for i in (1,3):
        r=radii[i]
        loft([ring(i,.947*r,-.041),ring(i,1.18*r,-.023),ring(i,1.17*r,.023),
              ring(i,1.04*r,.04)],8 if i==1 else 11,False)

start()
block(0,.053,0,2.99,.187,3.94,3)
for row in range(5):
    n=4+row%2
    for i in range(n):
        block((i-(n-1)/2)*2.62/n,-.087,.448+.609*row,2.62/n-.011,.186,.602,
              rng.choice((0,0,1,4)),.025)
for i in range(-2,3):
    block(i*.596,-.192,3.535,.589,.547,.435,1,.048)
    block(i*.596,-.185,0,.59,.553,.452,1,.046)
for s in (-1,1):
    block(s*1.295,-.19,.452,.353,.471,3.143,1,.032)
    for z in (.47,3.039):
        block(s*1.295,-.201,z,.378,.513,.263,0)
        emblem(s*1.295,-.462,z+.134,.132,9)
    boss(s*1.068,-.302,1.072,.421,0,.213,16)
    curl(s*1.068,-.53,1.072,.347,s)
    horn([(s*1.173,-.322,1.31),(s*1.228,-.365,1.584),
          (s*1.209,-.412,1.969),(s*1.168,-.417,2.292),
          (s*1.08,-.434,2.46),(s*.907,-.496,2.513),
          (s*.766,-.545,2.546)],[.129,.114,.099,.114,.151,.236,.35],12)
block(0,-.227,1.337,.415,.236,1.333,0,.057)
emblem(0,-.349,2.029,.502,9)
emblem(0,-.375,2.029,.271,10)
wall=finish('Sounding wall')

start()
for i in range(-2,3):
    block(i*.598,-.087,0,.588,.376,.818,1 if i%2 else 0)
    block(i*.598,-.099,.803,.59,.473,.167,1)
for s in (-1,1):
    boss(.983*s,-.293,.404,.327,4,.112,12)
    curl(.983*s,-.415,.404,.286,s)
emblem(0,-.293,.459,.252,10)
low=finish('Low course')

start()
for i in range(4):
    block(0,0,i,.632,.632,.998,i%2,.037)
for z in (0,3.564):block(0,0,z,.814,.814,.433,1,.051)
for i in range(4):
    j=len(verts)
    boss(0,-.329,.982,.371,0,.081,16)
    curl(0,-.423,.982,.321)
    emblem(0,-.327,2.815,.26,10)
    turn(j,i*pi/2)
pier=finish('Scroll pier')

start()
# The three bells share one amethyst sound box and three blocked subtiles.
block(0,0,0,2.776,.876,.187,0,.038)
block(0,0,.178,2.59,.797,.425,4,.04)
block(0,0,.573,2.697,.872,.135,2,.022)
for s in (-1,1):
    boss(1.029*s,-.334,.406,.347,0,.097,16)
    curl(1.029*s,-.448,.406,.287,s)
    block(s*1.227,0,0,.362,.948,.17,1,.031)
    horn([(s*.431,.018,.713),(s*.622,.014,.908),(s*.752,.012,.824),
          (s*.901,.01,.957),(s*.884,-.015,1.224),(s*1.031,-.084,1.386),
          (s*1.226,-.152,1.424),(s*1.339,-.181,1.451)],
          [.107,.085,.086,.099,.117,.163,.249,.327])
    for i in range(3):
        r=.203+i*.089
        tube([(s*(.675-r*sin(k*pi/12)),-.41,.211+r*cos(k*pi/12)) for k in range(7)],.015,13,4)
emblem(0,-.425,.413,.242,9)
emblem(0,-.452,.413,.137,10)
lathe(0,0,[(.69,.33),(.735,.435),(.799,.438)],9,12)
lathe(0,0,[(.796,.355),(.934,.417),(1.086,.401),(1.227,.251)],13,10)
lathe(0,0,[(.967,.413),(1.034,.418)],14,10)
for i in range(8):
    a=i*pi/4
    tube([(r*sin(a),r*cos(a),z) for r,z in ((.343,.752),(.429,.967),(.405,1.092),(.257,1.227))],.034,9)
lathe(0,0,[(1.154,.303),(1.226,.352),(1.316,.288)],9,12)
horn([(0,0,1.274),(-.135,.04,1.44),(-.168,.081,1.61),(-.135,.084,1.82),
      (0,.037,2.016),(.104,-.047,2.147),(.189,-.127,2.273),(.255,-.205,2.403)],
      [.2,.147,.142,.181,.239,.311,.443,.536],18)
# Flatten only the bell depth to stay within the plinth's footprint.
verts[:] = [(x,max(-.49,min(.49,y*.72 if z>1.31 else y)),z) for x,y,z in verts]
organ=finish('Choir of brass')

start()
block(0,0,0,1.82,.632,.162,1)
for s in (-1,1):
    block(s*.699,0,.113,.341,.588,.227,0)
    block(s*.699,0,.32,.172,.23,1.334,1)
    boss(s*.699,-.122,.433,.207,0,.105,12)
    curl(s*.699,-.235,.433,.171,s,9)
    for z in (.659,1.388):block(s*.699,0,z,.197,.274,.094,9,.012)
tube([(-.699,0,1.549),(-.658,0,1.744),(-.416,0,1.849),(0,0,1.93),
      (.416,0,1.849),(.658,0,1.744),(.699,0,1.549)],.134,1,8)
tube([(-.67,0,1.557),(.67,0,1.557)],.045,8)
emblem(0,-.143,1.913,.17,10)
for i in range(-1,2):
    x=.314*i
    bottom=.42+.171*abs(i)+i*.079
    tube([(x,0,1.557),(x,0,1.31)],.018,11,5)
    for z in (1.523,1.326):boss(x,-.006,z,.051,9,.052)
    tube([(x-.079,0,1.33),(x-.079,0,bottom+.08),(x,0,bottom),(x+.079,0,bottom+.08),(x+.079,0,1.33)],.043,9)
    tube([(x,0,1.304),(x,0,bottom-.081)],.015,11,4)
    lathe(x,0,[(bottom-.16,.033),(bottom-.095,.07),(bottom-.044,.041)],9,8)
chimes=finish('Chime frame')

start()
lathe(0,0,[(0,.453),(.141,.46),(.214,.352),(.307,.283),(.42,.156),
           (.614,.141),(.796,.317),(.847,.351)],1,8)
for z,r in ((.157,.424),(.752,.307)):lathe(0,0,[(z,r),(z+.044,r)],9,8)
lathe(0,0,[(.808,.296),(.913,.435),(1.043,.481)],12,12)
lathe(0,0,[(1.021,.482),(1.077,.492)],9,12)
lathe(0,0,[(1.075,.43),(1.106,.378),(1.119,.211)],13,12)
lathe(0,0,[(1.12,.114),(1.138,.07)],14,10)
for i in range(4):
    j=len(verts)
    boss(0,-.149,.531,.174,4,.081,12)
    curl(0,-.247,.531,.142,1,9)
    emblem(0,-.47,.949,.147,9)
    turn(j,i*pi/2)
bowl=finish('Amethyst basin')
# One planar projection across the liquid and its raised centre for the ripples.
for poly,slot in zip(bowl.data.polygons,geometry['slots']):
    if slot in (13,14):
        for loop,vi in zip(poly.loop_indices,poly.vertices):
            x,y,z=verts[vi]
            bowl.data.uv_layers.active.data[loop].uv=((slot%4+.5+x)/4,(.5+y)/4)

start()
for i in range(4):
    j=len(verts)
    tube([(.393,0,.058),(.351,0,.06),(.285,0,.169),(.275,0,.351)],.064,0,6)
    lathe(.358,0,[(.014,.072),(.079,.093)],9,8)
    turn(j,i*pi/2+pi/4)
lathe(0,0,[(.273,.369),(.359,.437),(.41,.464)],4,16)
lathe(0,0,[(.388,.466),(.441,.47)],9,16)
for i in range(4):
    j=len(verts)
    lathe(0,-.422,[(.199,.072),(.351,.029),(.4,.032)],7,6)
    boss(0,-.41,.389,.051,9,.062)
    turn(j,i*pi/2)
loft([[(r*cos(t)*(1+.046*cos(8*t)),r*sin(t)*(1+.046*cos(8*t)),z+.019*cos(8*t))
       for t in [i*pi/16 for i in range(32)]]
      for r,z in ((.413,.43),(.451,.51),(.401,.603),(.286,.647),(.073,.612))],7)
lathe(0,0,[(.593,.083),(.647,.049)],9,8)
seat=finish('Velvet stool')

parts=(wall,low,pier,organ,chimes,bowl,seat)
export=runpy.run_path(str(root/'tools/room_static.py'))['export']
export(out/'mesh/nexus-scavenger.dat',b'KNSCAV01',[ob.name for ob in parts],384*1024)
start()
block(0,0,-.12,3,3,.12,0,0)
tiles=[finish(name,studio(name)) for name in ('porphyry','inlay','spiral')]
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
    place(tiles[1],x,3)
    place(tiles[0 if x else 2],x,0)
place(organ,0,2.514)
place(chimes,-3,2.264)
place(chimes,3,2.264)
for s in (-1,1):
    place(pier,s*4.394,4.301)
    place(bowl,s*2.213,.063)
    place(seat,s*3.351,-.5)
for x,y,z,p,c in [(-3,-4,7,1420,(1,.761,.56)),(4,4,6,990,(.52,.71,1)),
                  (2.2,.1,1.42,5,(.6,.15,1)),(-2.2,.1,1.42,5,(.6,.15,1)),(0,2.04,1.11,9,(.52,.09,1))]:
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
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Scavenger.blend'))
bpy.ops.render.render(write_still=True)
