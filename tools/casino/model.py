"""The casino. One Blender unit is one navigable subtile.

Every piece faces -Y (south). The engine turns the wall pieces so they back
onto a wall, and spins the roulette wheel about its spindle.
"""
from pathlib import Path
from math import pi, sin, cos, sqrt
from mathutils import Vector
import bpy
import runpy

root = Path(__file__).resolve().parents[2]
out = root/'art/casino'
(out/'mesh').mkdir(parents=True,exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = 'CYCLES'
scene.cycles.samples = 12
scene.cycles.max_bounces = 3
scene.world = bpy.data.worlds.new('Casino')
scene.world.color = (.08,.1,.09)
# tools/casino/build.sh writes the maps and PhotoCraft finishes the base colour first.
studio = runpy.run_path(str(root/'tools/room_pbr.py'),init_globals={'room':'casino','seed':2523})['studio_material']
hardware = studio('casinokit')
glow = hardware.copy()
geometry = runpy.run_path(str(root/'tools/room_geometry.py'),
    init_globals=dict(scene=scene,hardware=hardware,glow=glow,wall_names=()))
for key in ('verts','face','loft','block','turn','lathe','tube','finish','rotate','boss','start'):
    globals()[key] = geometry[key]

# Atlas slots: jet stone 0, jet alternate 1, dark hardwood 2, mahogany 3,
# dark iron 4, brass 5, gold 6, bright gold 7, ruby glass 8, green velvet 9,
# owner colour 10, green felt 11, ivory 12, red pocket 13, black pocket 14
# and recess shadow 15.

def plate(x,y,z,outline,depth,m):
    """Extrude an anticlockwise outline in the XZ plane towards -Y."""
    loft([[(x+u,y-t,z+v) for u,v in outline] for t in (0,depth)],m)

def bowtie(x,y,z,r,m=7):
    plate(x,y,z,[(-r,-.62*r),(0,-.2*r),(r,-.62*r),(r,.62*r),(0,.2*r),(-r,.62*r)],.02,m)

def diamond(x,y,z,r,m=7):
    """The split gold diamond, facing -Y."""
    plate(x,y,z,[(0,-1.5*r),(r,0),(0,1.5*r),(-r,0)],.022,m)
    plate(x,y-.022,z,[(0,-1.05*r),(.14*r,0),(0,1.05*r),(-.14*r,0)],.01,10)

def disc_y(x,y,z,r,depth,m,n=12):
    """A disc facing -Y: a short cylinder along Y."""
    loft([[(x+r*cos(2*pi*k/n),y-t,z+r*sin(2*pi*k/n)) for k in range(n)] for t in (0,depth)],m)

from random import Random

def band(x,y,profile,m,n=10):
    """A lathe without end caps, for rims and rings on other surfaces."""
    loft([[(x+r*cos(2*pi*(k+.5)/n),y+r*sin(2*pi*(k+.5)/n),z) for k in range(n)] for z,r in profile],m,cap=False)

def gem(x,y,z,r,m=8,depth=.03):
    """A cut gem facing -Y: a pointed oval with a raised table."""
    plate(x,y,z,[(0,-1.6*r),(r,-.5*r),(r,.5*r),(0,1.6*r),(-r,.5*r),(-r,-.5*r)],depth,m)

def sconce(x,y,z):
    """A brass sconce with a hexagonal ruby glass lantern and a ruby drop."""
    plate(x,-.0,z-.12,[(-.05,-.12),(.05,-.12),(.07,.1),(-.07,.1)],.03,5)
    tube([(x,-.03,z),(x,-.12,z+.02),(x,-.18,z+.0)],.022,5,6)
    lathe(x,-.19,[(z-.02,.07),(z+.02,.075),(z+.04,.06)],5,6)
    lathe(x,-.19,[(z+.04,.06),(z+.12,.07),(z+.24,.06),(z+.28,.045)],8,6)
    for k in range(6):
        a=2*pi*(k+.5)/6
        tube([(x+.066*cos(a),-.19+.066*sin(a),z+.05),(x+.072*cos(a),-.19+.072*sin(a),z+.24)],.009,7,3)
    lathe(x,-.19,[(z+.27,.06),(z+.31,.05),(z+.36,.025),(z+.42,.026)],5,6)
    lathe(x,-.19,[(z-.03,.04),(z-.09,.035),(z-.2,.026)],8,6)
    lathe(x,-.19,[(z-.2,.026),(z-.22,.03),(z-.24,.026)],5,6)

def casino_wall():
    """Jet stone between gem-set end piers, round a scalloped arch of gold fan
    tracery over pleated green velvet, with twin ruby sconces."""
    start()
    rnd=Random(25)
    block(0,.09,0,2.99,.24,3.6,0,.02)
    # Three lobes of the scalloped arch head over a transom at z 1.5.
    TRANSOM=1.5
    lobes=[(-.6,.44),(0,.52),(.6,.44)]
    def env(x):
        top=0.
        for cx,r in lobes:
            if abs(x-cx)<r:
                top=max(top,TRANSOM+.95*r*sqrt(1-((x-cx)/r)**2))
        return top
    def cut(z):
        if z<TRANSOM:
            return 1.08
        best=0.
        for k in range(105):
            x=k/100
            if env(x)+.08>z:
                best=x
        return best+.1 if best>0 else 0.
    # Coursed jet stone, cut round the arch.
    for row in range(7):
        z0=.3+row*.4
        c=cut(z0)
        spans=[(-1.12,1.12)] if c==0 else [(-1.12,-c),(c,1.12)]
        for a,b in spans:
            x=a+(.1*rnd.random() if row%2 else 0.)
            if x-a>.14:
                block((a+x)/2,-.0,z0+.015,x-a-.03,.1,.37,1,.0)
            while x<b-.06:
                w=min(rnd.uniform(.3,.55),b-x)
                if b-x-w<.18:
                    w=b-x
                if w<.14:
                    break
                block(x+w/2,-.01-rnd.uniform(0,.03),z0+.015,w-.03,.1,.37-rnd.uniform(0,.03),rnd.choice((0,0,1)),.03)
                x+=w
    # End piers with a plinth, gold bowties and a gem-set diamond plaque.
    for sgn in (-1,1):
        px=sgn*1.31
        block(px,-.07,0,.36,.24,.4,1,.035)
        block(px,-.06,.4,.32,.2,2.44,0,.035)
        block(px,-.08,2.84,.36,.24,.12,1,.02)
        plate(px,-.16,1.25,[(0,-.3),(.09,0),(0,.3),(-.09,0)],.02,6)
        plate(px,-.18,1.25,[(0,-.18),(.03,0),(0,.18),(-.03,0)],.015,10)
        bowtie(px,-.165,2.1,.05,6)
        bowtie(px,-.165,.62,.05,6)
    # Velvet: deep pleats under the transom, and a pleated fill behind the fans.
    block(0,.02,.3,2.1,.06,1.9,15,0)
    n=16
    for k in range(n):
        x0=-1.02+2.04*k/n
        x1=-1.02+2.04*(k+1)/n
        xm=(x0+x1)/2
        loft([[(x0,-.0,z),(xm,-.1,z),(x1,-.0,z),(xm,-.03,z)] for z in (.3,TRANSOM)],9)
        top=max(env(x0),env(x1),env(xm))
        if top>TRANSOM:
            loft([[(x0,-.0,z),(xm,-.05,z),(x1,-.0,z),(xm,-.02,z)] for z in (TRANSOM,top-.02)],9)
    # A scalloped valance at the top of the curtain.
    for k in range(8):
        cx=-.9+.257*k
        pts=[(cx-.128+.256*t/6,TRANSOM-.02-.11*sin(pi*t/6)) for t in range(7)]
        outline=[(u,v) for u,v in pts]+[(cx+.128,TRANSOM-.01),(cx-.128,TRANSOM-.01)]
        loft([[(u,-.12,v) for u,v in outline],[(u,-.14,v) for u,v in outline]],9)
        tube([(u,-.145,v) for u,v in pts],.012,6,3)
    # Gold tracery: lobe frames, fan ribs, hubs, the transom and jambs.
    for cx,r in lobes:
        pts=[(cx+r*cos(pi*k/12),TRANSOM+.95*r*sin(pi*k/12)) for k in range(13)]
        pts=[(u,v) for u,v in pts if v+.001>=env(u)-.02]
        if len(pts)>1:
            tube([(u,-.13,v) for u,v in pts],.035,6,5)
        for k in range(1,8):
            a=pi*k/8
            u,v=cx+.95*r*cos(a),TRANSOM+.92*r*sin(a)
            if v<env(u)-.06:
                continue
            tube([(cx+.13*cos(a),-.11,TRANSOM+.12*sin(a)),(u,-.11,v)],.016,6,4)
        pts=[(cx+.13*cos(pi*k/8),TRANSOM+.12*sin(pi*k/8)) for k in range(9)]
        tube([(u,-.12,v) for u,v in pts],.022,6,4)
        gem(cx,-.13,TRANSOM+.05,.03,8)
    tube([(-1.04,-.13,TRANSOM),(1.04,-.13,TRANSOM)],.03,6,5)
    for sgn in (-1,1):
        tube([(sgn*1.04,-.13,.3),(sgn*1.04,-.13,TRANSOM)],.045,6,6)
        block(sgn*1.04,-.13,.26,.14,.14,.1,6,.02)
    block(0,-.05,.26,2.14,.12,.06,6,.01)
    plate(0,-.15,TRANSOM+.5,[(0,-.12),(.08,0),(0,.16),(-.08,0)],.025,6)
    gem(0,-.175,TRANSOM+.51,.035,10)
    for sgn in (-1,1):
        plate(sgn*.6,-.15,TRANSOM+.42,[(0,-.07),(.05,0),(0,.1),(-.05,0)],.02,6)
    # Twin ruby sconces.
    for sgn in (-1,1):
        sconce(sgn*1.16,-.2,1.55)
    # Plinth and coping.
    for i in range(5):
        block((i-2)*.598,-.04,0,.59,.3,.3,1 if i%2 else 0,.03)
    block(0,-.2,.29,2.24,.02,.02,6,0)
    for i in range(4):
        block((i-1.5)*.75,-.05,3.0,.745,.4,.1,6,.01)
        block((i-1.5)*.75,-.05,3.1,.745,.4,.32,1,.04)
    return finish('Casino wall')

def casino_low():
    start()
    for i in range(5):
        block((i-2)*.598,-.04,0,.59,.3,.6,0 if i%2 else 1,.03)
        block((i-2)*.598,-.06,.58,.592,.34,.1,6,.01)
        block((i-2)*.598,-.06,.68,.592,.34,.08,1,.02)
    for sgn in (-1,1):
        block(sgn*1.31,-.08,0,.34,.24,.62,1,.035)
        block(sgn*1.31,-.1,.62,.36,.28,.12,0,.03)
        bowtie(sgn*1.31,-.225,.32,.045,6)
    for x in (-.7,.7):
        gem(x,-.2,.32,.035,8)
    plate(0,-.2,.32,[(0,-.12),(.07,0),(0,.12),(-.07,0)],.02,6)
    gem(0,-.22,.32,.03,10)
    return finish('Low casino course')

TABLE_TOP=.66
WHEEL_X=-.74

def gaming_table():
    """The grand gaming table: a carved hardwood body with gold trim, ruby
    gems and green velvet swags, a green felt layout with gold marks and the
    roulette bowl at its west end (the wheel itself turns separately)."""
    start()
    # Stadium outline: a rectangle with round ends.
    def stadium(hw,hd,n=8):
        pts=[]
        for k in range(n+1):
            a=-pi/2+pi*k/n
            pts.append((hw-hd+hd*cos(a),hd*sin(a)))
        for k in range(n+1):
            a=pi/2+pi*k/n
            pts.append((-(hw-hd)+hd*cos(a),hd*sin(a)))
        return pts
    def ring(pts,z):
        return [(u,v,z) for u,v in pts]
    # Plinth, body, and the overhanging top with a gold lip.
    loft([ring(stadium(1.18,.5),0),ring(stadium(1.18,.5),.08)],2)
    loft([ring(stadium(1.08,.44),.08),ring(stadium(1.12,.46),.2),ring(stadium(1.06,.42),.48),ring(stadium(1.14,.48),.54)],2)
    loft([ring(stadium(1.32,.66),.54),ring(stadium(1.34,.68),.58),ring(stadium(1.34,.68),.62)],3)
    loft([ring(stadium(1.35,.69),.6),ring(stadium(1.35,.69),.64)],6)
    loft([ring(stadium(1.26,.6),TABLE_TOP-.03),ring(stadium(1.26,.6),TABLE_TOP)],11)
    loft([ring(stadium(1.33,.67),TABLE_TOP-.02),ring(stadium(1.31,.65),TABLE_TOP+.03),ring(stadium(1.27,.61),TABLE_TOP+.03),ring(stadium(1.26,.6),TABLE_TOP-.01)],3,cap=False)
    # Carved legs at the four corners and pillars along the sides.
    for sx in (-.86,.86):
        for sy in (-.4,.4):
            block(sx,sy,0,.2,.16,.12,3,.02)
            lathe(sx,sy,[(.12,.08),(.2,.06),(.36,.05),(.48,.08),(.54,.06)],3,8)
            band(sx,sy,[(.28,.065),(.31,.065)],6,8)
    # Velvet swags with gold fringe hang between the legs on both long sides.
    for side in (-1,1):
        for cx in (-.43,.43):
            pts=[(cx-.4,.5),(cx-.2,.34),(cx,.3),(cx+.2,.34),(cx+.4,.5)]
            y=side*.47
            loft([[(u,y+side*d,v) for u,v in pts] for d in (0,.02)],9,cap=False)
            loft([[(u,y+side*.02,v-.035) for u,v in pts],[(u,y+side*.02,v) for u,v in pts]],6,cap=False)
            loft([[(u,y+side*.02,v) for u,v in pts],[(u,y,v+.0) for u,v in pts]],9,cap=False)
        # Central gold emblem plaque with the owner's diamond.
        j=len(verts)
        plate(0,-.45,.3,[(-.24,.12),(0,.02),(.24,.12),(.16,.2),(0,.16),(-.16,.2)],.02,6)
        plate(0,-.47,.18,[(0,-.0),(.06,.12),(0,.24),(-.06,.12)],.02,6)
        plate(0,-.49,.25,[(0,-.0),(.022,.06),(0,.12),(-.022,.06)],.012,10)
        if side>0:
            for i in range(j,len(verts)):
                u,v,w=verts[i]
                verts[i]=(-u,-v,w)
    # Ruby gems round the rim.
    # On the straight sides, where the rim runs parallel to them.
    for sx in (-.58,-.3,.3,.58):
        for side in (-1,1):
            j=len(verts)
            gem(sx,-.69,.6,.026,8,.02)
            if side>0:
                for i in range(j,len(verts)):
                    u,v,w=verts[i]
                    verts[i]=(-u,-v,w)
    # Gold marks on the felt: a three-cell band with diamonds.
    z=TABLE_TOP+.002
    for x0 in (-.2,.2,.6,1.0):
        block(x0,0,z,.016,.62,.004,6,0)
    for y0 in (-.31,.31):
        block(.4,y0,z,1.22,.016,.004,6,0)
    for cx in (0,.4,.8):
        d=[(cx,-.15),(cx+.12,0),(cx,.15),(cx-.12,0)]
        for k in range(4):
            a,b=d[k],d[(k+1)%4]
            tube([(a[0],a[1],z+.002),(b[0],b[1],z+.002)],.008,6,3)
    # The roulette bowl: a hardwood ring with a gold rim round the wheel.
    band(WHEEL_X,0,[(TABLE_TOP-.01,.5),(TABLE_TOP+.08,.5),(TABLE_TOP+.1,.47),(TABLE_TOP+.1,.43),(TABLE_TOP+.02,.4),(TABLE_TOP-.02,.38)],3,20)
    lathe(WHEEL_X,0,[(TABLE_TOP-.04,.39),(TABLE_TOP-.02,.39)],15,20)
    band(WHEEL_X,0,[(TABLE_TOP+.08,.505),(TABLE_TOP+.12,.495),(TABLE_TOP+.125,.46),(TABLE_TOP+.1,.45)],6,20)
    return finish('Gaming table')

def roulette_wheel():
    """The turning roulette wheel: red and black pockets round a gold-ringed
    hub with a gold turret spindle. Its origin is the spindle at table height."""
    start()
    n=16
    z=.04
    for k in range(n):
        a0=2*pi*k/n
        a1=2*pi*(k+1)/n
        m=13 if k%2 else 14
        if k==0:
            m=11
        loft([[(r*cos(a0),r*sin(a0),z),(r*cos(a1),r*sin(a1),z),(rr*cos(a1),rr*sin(a1),z),(rr*cos(a0),rr*sin(a0),z)] for r,rr in ((.37,.25),)]+
             [[(.37*cos(a0),.37*sin(a0),z-.02),(.37*cos(a1),.37*sin(a1),z-.02),(.25*cos(a1),.25*sin(a1),z-.02),(.25*cos(a0),.25*sin(a0),z-.02)]],m)
    for k in range(n):
        a=2*pi*k/n
        j=len(verts)
        block(0,0,z,.12,.012,.025,6,0)
        for i in range(j,len(verts)):
            u,v,w=verts[i]
            verts[i]=(u+.31,v,w)
        turn(j,a)
    lathe(0,0,[(z-.02,.25),(z+.02,.25),(z+.04,.22),(z+.05,.12)],2,16)
    band(0,0,[(z+.04,.2),(z+.06,.19)],6,16)
    for k in range(4):
        a=pi/2*k
        tube([(.04*cos(a),.04*sin(a),z+.08),(.16*cos(a),.16*sin(a),z+.07),(.19*cos(a),.19*sin(a),z+.09)],.012,6,4)
    lathe(0,0,[(z+.05,.06),(z+.09,.05),(z+.13,.03),(z+.16,.045),(z+.19,.03),(z+.26,.026),(z+.3,.035),(z+.34,.026)],6,10)
    lathe(0,0,[(z+.34,.026),(z+.38,.03)],7,8)
    lathe(.34,0,[(z,.026),(z+.03,.026)],12,6)
    return finish('Roulette wheel')

def dice_table():
    """A miniature octagonal dice table on a fluted pedestal, felt topped,
    with two ivory dice."""
    start()
    lathe(0,0,[(0,.26),(.06,.26),(.08,.2)],2,8)
    lathe(0,0,[(.08,.14),(.18,.1),(.36,.09),(.46,.13),(.5,.2)],2,8)
    band(0,0,[(.22,.105),(.25,.105)],6,8)
    for k in range(8):
        a=2*pi*(k+.5)/8
        gem(0,-.1,.32,.016,8,.012)
        turn(len(verts)-12,a)
    lathe(0,0,[(.5,.3),(.55,.31),(.6,.31),(.62,.29)],3,8)
    band(0,0,[(.548,.315),(.575,.315)],6,8)
    lathe(0,0,[(.6,.27),(.61,.26)],11,8)
    lathe(0,0,[(.61,.29),(.64,.29),(.64,.26),(.6,.255)],3,8)
    for k in range(4):
        a=2*pi*k/4+pi/8
        j=len(verts)
        plate(0,-.31,.5,[(0,0),(.05,.05),(0,.1),(-.05,.05)],.012,6)
        turn(j,a)
    for dx,dy,a in ((-.06,.02,.3),(.07,-.05,.9)):
        j=len(verts)
        block(0,0,.61,.075,.075,.075,12,.012)
        turn(j,a,dx,dy)
    for dx,dy,a in ((-.06,.02,.3),(.07,-.05,.9)):
        for ox,oy in ((-.018,-.018),(.018,.018),(0,0)):
            u=ox*cos(a)-oy*sin(a); v=oy*cos(a)+ox*sin(a)
            block(dx+u,dy+v,.686,.012,.012,.004,14,0)
    return finish('Dice table')

def stool():
    """A high stool: green velvet seat with gold studs, turned legs and a
    brass foot ring."""
    start()
    for k in range(4):
        a=2*pi*(k+.5)/4
        tube([(.1*cos(a),.1*sin(a),.56),(.15*cos(a),.15*sin(a),0)],.025,2,5)
    lathe(0,0,[(.2,.13),(.23,.13)],5,12)
    lathe(0,0,[(.55,.13),(.58,.16),(.6,.165)],2,12)
    lathe(0,0,[(.6,.16),(.66,.17),(.7,.15),(.72,.06)],9,12)
    band(0,0,[(.62,.172),(.635,.172)],7,12)
    return finish('High stool')

def chest(open_):
    """The brass payout chest with a crest and ruby gems. Open: the coin
    drawer stands out heaped with gold. Shut: the drawer is locked."""
    start()
    block(0,0,0,.62,.5,.08,5,.02)
    block(0,0,.08,.56,.44,.56,5,.03)
    for sx in (-.29,.29):
        block(sx,0,.08,.06,.48,.56,6,.015)
        gem(sx,-.25,.44,.03,8)
    # Domed lid.
    n=10
    rings=[]
    for y in (-.23,.23):
        rings.append([(.29*cos(pi*k/n),y,.64+.16*sin(pi*k/n)) for k in range(n+1)])
    loft(rings,6)
    for y0 in (-.18,0,.18):
        loft([[(.3*cos(pi*k/n),y0+d,.64+.17*sin(pi*k/n)) for k in range(n+1)] for d in (-.02,.02)],5)
    # Crest with a ruby.
    plate(0,-.06,.8,[(-.12,0),(.12,0),(.08,.1),(.03,.12),(0,.2),(-.03,.12),(-.08,.1)],.04,6)
    gem(0,-.1,.9,.035,8)
    # Front: a gold diamond plaque with the owner's mark, and the coin chute.
    plate(0,-.225,.48,[(0,-.1),(.07,0),(0,.1),(-.07,0)],.02,6)
    plate(0,-.245,.48,[(0,-.06),(.025,0),(0,.06),(-.025,0)],.012,10)
    block(0,-.224,.16,.36,.01,.2,15,0)
    if open_:
        block(0,-.36,.14,.34,.28,.04,5,.008)
        for sx in (-.17,.17):
            block(sx,-.36,.14,.02,.28,.12,5,.004)
        block(0,-.5,.14,.34,.02,.12,5,.004)
        rnd=Random(3)
        for k in range(18):
            u=rnd.uniform(-.13,.13); v=rnd.uniform(-.47,-.25)
            lathe(u,v,[(.18+.012*(k%3),.035),(.19+.012*(k%3),.035)],7,6)
        lathe(0,-.36,[(.18,.13),(.24,.09),(.27,.03)],7,8)
    else:
        block(0,-.24,.16,.34,.03,.18,5,.008)
        block(0,-.26,.2,.06,.02,.06,4,.004)
        tube([(-.02,-.265,.26),(-.02,-.265,.29),(.02,-.265,.29),(.02,-.265,.26)],.008,4,4)
    return finish('Payout chest open' if open_ else 'Payout chest shut')

def coin_urn():
    """A brass urn heaped with gold, with ruby studs, for a corner."""
    start()
    lathe(0,0,[(0,.14),(.04,.14),(.06,.09),(.12,.08),(.16,.16),(.3,.2),(.42,.17),(.48,.13),(.52,.16)],5,12)
    band(0,0,[(.28,.205),(.31,.205)],6,12)
    lathe(0,0,[(.5,.15),(.56,.12),(.6,.05)],7,10)
    rnd=Random(5)
    for k in range(10):
        a=rnd.uniform(0,2*pi); r=rnd.uniform(.0,.12)
        lathe(r*cos(a),r*sin(a),[(.53+.01*(k%4),.03),(.54+.01*(k%4),.03)],7,6)
    for k in range(4):
        gem(0,-.2,.3,.022,8,.015)
        turn(len(verts)-12,pi/2*k+pi/4)
    return finish('Coin urn')

parts=(casino_wall(),casino_low(),gaming_table(),roulette_wheel(),dice_table(),stool(),chest(True),chest(False),coin_urn())
import bmesh
for ob in parts:
    bm=bmesh.new(); bm.from_mesh(ob.data)
    bmesh.ops.recalc_face_normals(bm,faces=bm.faces)
    bm.to_mesh(ob.data); bm.free()
export=runpy.run_path(str(root/'tools/room_static.py'))['export']
export(out/'mesh/nexus-casino-kit.dat',b'KNCASI01',[ob.name for ob in parts],512*1024)
start()
block(0,0,-.12,3,3,.12,0,0)
tiles=[finish(name,studio(name)) for name in ('checker','border','wheel')]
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

wall,low,table,wheel,dice,seat,chest_open,chest_shut,urn=parts
place(wall,-3,4.43); place(wall,0,4.43); place(wall,3,4.43)
for x in (-3,0,3):
    place(tiles[1],x,3,a=pi)
place(tiles[0],-3,0); place(tiles[0],0,0); place(tiles[2],3,0)
place(table,0,0); place(wheel,WHEEL_X,0,TABLE_TOP)
place(dice,3,0); place(seat,3.8,0); place(seat,2.2,0)
place(dice,-3,3.82); place(seat,-.4,3.82); place(seat,.4,3.82); place(urn,4.08,4.0)
place(chest_open,-3.6,-.9,a=pi); place(chest_shut,-2.4,-.9,a=pi)
for x,y,z,p,c in [(-3,-4,7,1300,(1,.9,.8)),(4,4,6,900,(1,.85,.75))]:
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
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Casino.blend'))
bpy.ops.render.render(write_still=True)
