"""The tavern. One Blender unit is one navigable subtile.

Every piece faces -Y (south). The engine turns the benches and kegs so they
back onto a wall.
"""
from pathlib import Path
from math import pi, sin, cos, sqrt
from mathutils import Vector
import bpy
import runpy

root = Path(__file__).resolve().parents[2]
out = root/'art/tavern'
(out/'mesh').mkdir(parents=True,exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = 'CYCLES'
scene.cycles.samples = 12
scene.cycles.max_bounces = 3
scene.world = bpy.data.worlds.new('Tavern')
scene.world.color = (.12,.1,.08)
# tools/tavern/build.sh writes the maps and PhotoCraft finishes the base colour first.
studio = runpy.run_path(str(root/'tools/room_pbr.py'),init_globals={'room':'tavern','seed':2423})['studio_material']
hardware = studio('tavernkit')
glow = hardware.copy()
geometry = runpy.run_path(str(root/'tools/room_geometry.py'),
    init_globals=dict(scene=scene,hardware=hardware,glow=glow,wall_names=()))
for key in ('verts','face','loft','block','turn','lathe','tube','finish','rotate','boss','start'):
    globals()[key] = geometry[key]

# Atlas slots: dark stone 0, stone alternate 1, russet oak 2, light oak 3,
# dark iron 4, copper 5, brass 6, gold 7, red brick 8, green cloth 9, owner
# colour 10, lamp glow 11, fire 12, bread 13, roast 14 and recess shadow 15.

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

def mug(x,y,z,s=1.):
    lathe(x,y,[(z,.035*s),(z+.09*s,.038*s),(z+.1*s,.03*s)],3,7)
    lathe(x,y,[(z+.02*s,.04*s),(z+.03*s,.04*s)],4,7)
    lathe(x,y,[(z+.07*s,.041*s),(z+.08*s,.041*s)],4,7)
    lathe(x,y,[(z+.095*s,.03*s),(z+.105*s,.025*s)],13,7)
    tube([(x+.038*s,y,z+.075*s),(x+.065*s,y,z+.06*s),(x+.038*s,y,z+.025*s)],.009*s,3,4)

from random import Random

def lantern(x,y,z):
    """A caged iron lantern with amber glass, hung from a scrolled bracket."""
    tube([(x,-.04,z+.5),(x,-.12,z+.52),(x,-.2,z+.5),(x,-.22,z+.44),(x,-.2,z+.4)],.02,4,4)
    tube([(x,-.04,z+.3),(x,-.12,z+.42),(x,-.2,z+.5)],.02,4,4)
    lathe(x,-.2,[(z+.33,.026),(z+.4,.026)],4,6)
    lathe(x,-.2,[(z+.27,.085),(z+.3,.07),(z+.33,.03)],4,8)
    block(x,-.2,z+.07,.1,.1,.2,11,.004)
    for dx in (-.055,.055):
        for dy in (-.055,.055):
            tube([(x+dx,-.2+dy,z+.06),(x+dx,-.2+dy,z+.28)],.009,4,3)
    for zz in (.13,.21):
        block(x,-.2,z+zz,.12,.12,.012,4,0)
    lathe(x,-.2,[(z+.0,.02),(z+.04,.07),(z+.07,.07)],4,8)

def keg_end(cx,cz):
    """The front half of a barrel lying in the hatch, head to the room: bulging
    light oak staves with dark seams, two heavy iron hoops, a staved head with
    the owner's diamond, a brass tap and a timber cradle under it."""
    n,r=12,.215
    back,head=-.05,-.225
    # Radius swells towards the middle of the barrel, which sits in the wall.
    rings=[]
    for i in range(5):
        t=i/4
        y=back+(head-back)*t
        rr=r*(1-.09*t*t)
        rings.append([(cx+rr*cos(2*pi*(k+.5)/n),y,cz+rr*sin(2*pi*(k+.5)/n)) for k in range(n)])
    # Staves alternate light and russet oak, so they read as separate boards.
    base=len(verts)
    for ring in rings:
        verts.extend(ring)
    for j in range(len(rings)-1):
        for k in range(n):
            a0=base+j*n+k;b0=base+j*n+(k+1)%n
            face((a0,b0,b0+n,a0+n),3 if k%2 else 2)
    # Hoops: one near the head, one further back.
    for t in (.22,.86):
        y=back+(head-back)*t
        rr=r*(1-.09*t*t)+.006
        loft([[(cx+rr*cos(2*pi*(k+.5)/n),y+d,cz+rr*sin(2*pi*(k+.5)/n)) for k in range(n)] for d in (.018,-.018)],4,cap=False)
    # The head: a chime ring, then the recessed staved disc.
    hr=r*.91
    loft([[(cx+hr*cos(2*pi*(k+.5)/n),head-d,cz+hr*sin(2*pi*(k+.5)/n)) for k in range(n)] for d in (0,.012)],2)
    loft([[(cx+.84*hr*cos(2*pi*(k+.5)/n),head-.012-d,cz+.84*hr*sin(2*pi*(k+.5)/n)) for k in range(n)] for d in (0,.006)],3)
    for k in (-1,0,1):
        u=k*.07
        h=sqrt(max(.0,(.82*hr)**2-u*u))
        block(cx+u,head-.0185,cz-h,.006,.003,2*h,15,0)
    diamond(cx,head-.02,cz+.06,.036)
    # Brass tap low on the head.
    tube([(cx,head-.018,cz-.1),(cx,head-.042,cz-.1),(cx,head-.042,cz-.15)],.014,6,5)
    lathe(cx,head-.042,[(cz-.17,.012),(cz-.15,.019),(cz-.13,.019)],6,6)
    block(cx,head-.042,cz-.085,.012,.04,.03,6,0)
    # Cradle: a chock either side of the barrel on a sill.
    for sgn in (-1,1):
        block(cx+sgn*.15,-.13,cz-r-.02,.07,.16,.13,2,.012)

def tavern_wall():
    """Stone between capped end piers, round an arched serving hatch: three
    keg ends with taps, a corbelled mug ledge, a green cloth and two caged
    amber lanterns."""
    start()
    rnd=Random(24)
    block(0,.09,0,2.99,.24,3.6,0,.02)
    # Irregular coursed stone, cut round the arch.
    def cut(z):
        if z>=2.34:
            return 0.
        if z<=1.6:
            return 1.0
        return .99*sqrt(max(0.,1-((z-1.6)/.76)**2))+.02
    for row in range(7):
        z0=.3+row*.4
        c=cut(z0)
        for sgn in (-1,1):
            spans=[(c,1.17)] if c>0 else []
            if c==0 and sgn>0:
                continue
            if c==0:
                spans=[(-1.17,1.17)]
            for a,b in spans:
                if c>0:
                    a,b=(a,b) if sgn>0 else (-b,-a)
                x=a+(.12 if row%2 else 0.)*rnd.random()
                first=True
                while x<b-.06:
                    w=min(rnd.uniform(.3,.55),b-x)
                    if first and row%2:
                        w=min(w,.25+rnd.random()*.1)
                    first=False
                    # Fold a short remainder into this stone rather than leave a sliver.
                    if b-x-w<.18:
                        w=b-x
                    if w<.14:
                        break
                    y=-.03-rnd.uniform(0,.035)
                    h=.37-rnd.uniform(0,.03)
                    block(x+w/2,y+.04,z0+.015,w-.03,.1,h,rnd.choice((0,0,1)),.03)
                    x+=w
    # End piers: base, three drums and a jutting cap.
    for sgn in (-1,1):
        px=sgn*1.31
        block(px,-.07,0,.36,.22,.36,1,.035)
        for k,(w,h) in enumerate(((.32,.74),(.3,.7),(.32,.74))):
            block(px,-.06,.36+sum((.74,.7,.74)[:k]),w,.18,h-.02,k%2,.035)
        block(px,-.08,2.54,.36,.22,.12,1,.02)
        block(px,-.1,2.9,.36,.26,.22,0,.035)
        bowtie(px,-.155,.75,.05)
        bowtie(px,-.155,.6,.05)
    # The hatch: a dark recess under the arch, dark panelling that follows the
    # arch's curve, a stone sill and three barrels lying in it.
    def arch_top(x):
        return 1.6+.56*sqrt(max(0.,1-(x/.75)**2))
    block(0,-.0,.3,1.5,.06,1.55,15,.01)
    for i in range(6):
        x0=-.75+.25*i
        top=min(arch_top(x0),arch_top(x0+.25))
        block(x0+.125,-.035,.3,.24,.03,top-.3,2,.008)
    block(0,-.11,.9,1.5,.16,.05,1,.012)
    for cx in (-.47,0,.47):
        keg_end(cx,1.19)
    # Voussoirs of the round arch, with a gold-keyed keystone.
    for k in range(13):
        a=pi*k/12
        j=len(verts)
        block(0,-.05,-.1,.21,.18,.2,1 if k%2 else 0,.03)
        rotate(j,'Y',-(a-pi/2),(0,0,0))
        for i in range(j,len(verts)):
            u,v,w=verts[i]
            verts[i]=(u+.86*cos(a),v,1.6+w+.86*sin(a)*.75)
    for sgn in (-1,1):
        for k in range(3):
            block(sgn*.86,-.05,.3+k*.43,.24 if k%2 else .27,.18,.42,k%2,.03)
    block(0,-.08,2.27,.27,.22,.32,1,.03)
    diamond(0,-.19,2.43,.06)
    # Mug ledge with a moulded front on corbels, mugs, a bottle and a loaf.
    block(0,-.13,.6,1.62,.19,.07,3,.015)
    block(0,-.225,.615,1.62,.02,.04,2,.006)
    for sgn in (-1,1):
        block(sgn*.62,-.1,.47,.12,.12,.13,2,.015)
        block(sgn*.62,-.13,.37,.1,.07,.1,2,.015)
    for x in (-.66,-.56,.33,.6):
        mug(x,-.15,.67,1.)
    lathe(-.33,-.14,[(.67,.035),(.75,.04),(.8,.028),(.84,.012),(.89,.012),(.9,.016)],9,7)
    lathe(.46,-.14,[(.67,.04),(.7,.055),(.74,.04)],13,7)
    plate(.1,-.237,.32,[(-.15,.34),(.15,.34),(.15,.0),(-.15,.0)],.012,9)
    block(.1,-.24,.64,.32,.04,.02,9,0)
    for k in range(7):
        tube([(.1-.13+.043*k,-.244,.32),(.1-.13+.043*k,-.244,.28)],.006,7,3)
    diamond(.1,-.25,.48,.035)
    for sgn in (-1,1):
        lantern(sgn*1.07,-.2,1.5)
    # Plinth and coping.
    for i in range(5):
        block((i-2)*.598,-.04,0,.59,.3,.3,1 if i%2 else 0,.03)
    for i in range(4):
        block((i-1.5)*.75,-.05,3.1,.745,.4,.32,1,.04)
    return finish('Tavern wall')

def tavern_low():
    start()
    for i in range(5):
        block((i-2)*.598,-.04,0,.59,.3,.6,0 if i%2 else 1,.03)
        block((i-2)*.598,-.06,.58,.592,.34,.14,1,.03)
    for sgn in (-1,1):
        block(sgn*1.31,-.08,0,.34,.24,.62,1,.035)
        block(sgn*1.31,-.1,.62,.36,.28,.12,0,.03)
        bowtie(sgn*1.31,-.225,.32,.045)
    for x in (-.7,.7):
        bowtie(x,-.2,.3,.05)
    diamond(0,-.2,.32,.05)
    return finish('Low tavern course')

def oven():
    """The main beehive bread oven, filling its slab: a stone plinth, brick
    courses, an arched firebox with loaves in the fire, a riveted copper
    flue, a bread peel and a stack of logs."""
    start()
    # Plinth of sixteen stones round a flagged top.
    for k in range(16):
        j=len(verts)
        block(0,-1.06,0,.42,.22,.24,k%2,.03)
        turn(j,2*pi*(k+.5)/16)
    lathe(0,0,[(.235,.99),(.24,.6),(.241,.02)],0,16)
    # Mortar core under the bricks, so joints read dark.
    def radius(z):
        t=min(1.,max(0.,(z-.24)/1.3))
        return .96*(1-t*t)**.42
    prof=[(z,max(.06,radius(z)-.06)) for z in (.24,.4,.6,.8,1.0,1.2,1.4,1.5)]
    lathe(0,0,prof,0,16)
    # Brick courses, staggered, leaving the firebox mouth open.
    for row in range(8):
        z0=.25+row*.155
        r=radius(z0+.075)
        if r<.15:
            continue
        n=max(6,round(2*pi*r/.27))
        w=2*pi*r/n
        for k in range(n):
            a=2*pi*(k+(.5 if row%2 else 0))/n
            bx,by=r*sin(a),-r*cos(a)
            if by<0 and abs(bx)<.56 and z0<.82:
                continue
            j=len(verts)
            block(0,-r,z0,w-.03,.13,.14,8,0)
            turn(j,a)
    lathe(0,0,[(1.47,.34),(1.52,.3),(1.56,.2)],8,10)
    # Firebox: a stone arch round the fire and loaves.
    for k in range(11):
        a=pi*k/10
        j=len(verts)
        block(0,-1.02,-.07,.16,.2,.14,1 if k%2 else 0,.025)
        rotate(j,'Y',-(a-pi/2),(0,0,0))
        for i in range(j,len(verts)):
            u,v,w=verts[i]
            verts[i]=(u+.46*cos(a),v,.3+w+.42*sin(a))
    for sgn in (-1,1):
        block(sgn*.46,-1.02,.24,.17,.2,.1,0,.02)
    block(0,-1.06,.66,.17,.24,.2,1,.025)
    diamond(0,-1.185,.77,.045)
    outline=[(.38,0),(.38,.06)]+[(.38*cos(pi*k/10),.06+.34*sin(pi*k/10)) for k in range(1,10)]+[(-.38,.06),(-.38,0)]
    plate(0,-.95,.24,outline,.01,15)
    plate(0,-.965,.24,[(u*.85,v*.8) for u,v in outline],.01,12)
    for x in (-.2,0,.2):
        lathe(x,-1.0,[(.25,.06),(.29,.075),(.33,.045)],13,8)
    block(0,-1.12,.2,.86,.18,.05,1,.012)
    for sgn in (-1,1):
        bowtie(sgn*.62,-1.18,.12,.045)
    # Copper flue with a riveted collar, an elbow and a cap.
    lathe(0,0,[(1.54,.2),(1.64,.2),(1.67,.16)],5,12)
    for k in range(8):
        a=2*pi*k/8
        block(.205*cos(a),.205*sin(a),1.58,.03,.03,.03,6,0)
    tube([(0,0,1.64),(0,0,2.05),(0,-.06,2.2),(0,-.24,2.26)],.12,5,12)
    lathe(0,0,[(1.85,.135),(1.9,.135)],6,12)
    lathe(0,-.27,[(2.14,.15),(2.32,.15),(2.36,.1)],5,12)
    # Bread peel leaning on the plinth, and a pyramid of logs.
    tube([(-1.08,-.72,.02),(-.86,-.52,1.15)],.024,3,5)
    j=len(verts)
    block(0,0,0,.3,.035,.36,3,.012)
    rotate(j,'Z',-pi/4,(0,0,0))
    for i in range(j,len(verts)):
        u,v,w=verts[i]
        verts[i]=(u-1.1,v-.74,w+.0)
    for k,(lx,lz) in enumerate([(-.17,.09),(0,.09),(.17,.09),(-.085,.24),(.085,.24),(0,.39)]):
        j=len(verts)
        tube([(lx,.28,lz),(lx,-.28,lz)],.085,2 if k%2 else 3,8)
        turn(j,pi/4)
        for i in range(j,len(verts)):
            u,v,w=verts[i]
            verts[i]=(u+.98,v-.98,w)
    return finish('Bread oven')

def table():
    """A laden round oak table with four stools: a roast on a platter, bread,
    cheese, a copper jug, a candle, greens and mugs, and a green runner."""
    start()
    lathe(0,0,[(.0,.16),(.06,.16),(.09,.09),(.5,.08),(.54,.12)],2,10)
    for k in range(4):
        j=len(verts)
        block(0,-.24,0,.09,.36,.07,2,.012)
        turn(j,pi/4+k*pi/2)
    lathe(0,0,[(.54,.6),(.6,.6),(.61,.59)],3,16)
    lathe(0,0,[(.545,.607),(.585,.607)],4,16)
    for x in (-.36,-.12,.12,.36):
        h=sqrt(.585**2-x*x)
        block(x,0,.609,.012,2*h,.004,15,0)
    block(0,-.08,.612,.26,1.18,.006,9,0)
    plate(0,-.6,.36,[(-.13,.25),(.13,.25),(.13,0),(-.13,0)],.012,9)
    for k in range(6):
        tube([(-.11+.044*k,-.607,.36),(-.11+.044*k,-.607,.32)],.007,7,3)
    diamond(0,-.62,.5,.035)
    # The feast.
    lathe(0,0,[(.615,.2),(.635,.22),(.64,.2)],6,12)
    lathe(-.01,.0,[(.64,.11),(.7,.14),(.78,.11),(.81,.04)],14,10)
    for sgn in (-1,1):
        tube([(sgn*.1,-.05,.69),(sgn*.2,-.1,.74)],.03,13,5)
        lathe(sgn*.21,-.1,[(.72,.03),(.76,.035),(.78,.02)],13,5)
    lathe(.3,-.2,[(.615,.08),(.66,.1),(.71,.07)],13,8)
    lathe(.36,.06,[(.615,.07),(.65,.085),(.69,.06)],13,8)
    plate(-.2,.36,.615,[(0,0),(.16,0),(0,.08)],.12,7)
    lathe(-.3,.18,[(.615,.07),(.7,.095),(.8,.07),(.86,.05),(.88,.07)],5,10)
    tube([(-.23,.18,.83),(-.2,.18,.76),(-.23,.18,.69)],.014,5,4)
    lathe(.12,.34,[(.615,.04),(.63,.05)],6,8)
    lathe(.12,.34,[(.63,.018),(.75,.018)],13,6)
    lathe(.12,.34,[(.75,.012),(.78,.016),(.8,.002+.01)],12,5)
    lathe(-.32,-.22,[(.615,.05),(.66,.09),(.67,.09)],2,10)
    lathe(-.32,-.22,[(.665,.07),(.69,.04)],9,8)
    for a in (2.0,3.0,4.3,5.3,.5,1.2):
        mug(.47*cos(a),.47*sin(a),.615,1.35)
    # Stools on the four sides.
    for k in range(4):
        a=k*pi/2
        sx,sy=.86*cos(a),.86*sin(a)
        lathe(sx,sy,[(.3,.15),(.36,.16),(.37,.15)],3,10)
        for m in range(3):
            b=a+2*pi*m/3+.4
            tube([(sx+.08*cos(b),sy+.08*sin(b),.3),(sx+.14*cos(b),sy+.14*sin(b),0)],.022,2,4)
    return finish('Dining table')

def bench():
    """A long plank bench with braced trestle legs, iron straps and the
    owner's plate."""
    start()
    for y,m in ((-.1,3),(.1,2)):
        block(0,y,.38,2.0,.19,.07,m,.015)
    block(0,0,.3,1.7,.09,.07,2,.012)
    for sgn in (-1,1):
        x=sgn*.74
        block(x,0,.33,.12,.36,.06,2,.012)
        for dy in (-1,1):
            j=len(verts)
            block(0,0,0,.1,.08,.36,2,.012)
            rotate(j,'X',dy*.3,(0,0,0))
            for i in range(j,len(verts)):
                u,v,w=verts[i]
                verts[i]=(u+x,v+dy*.06,w)
            block(x,dy*.17,0,.13,.08,.04,2,.01)
        block(x,0,.12,.1,.32,.05,2,.01)
        for y in (-.19,.19):
            block(sgn*.95,y,.37,.06,.012,.09,4,0)
    block(0,-.195,.36,.2,.014,.1,4,.004)
    diamond(0,-.203,.41,.03)
    mug(.6,-.05,.45,1.1)
    return finish('Bench')

def barrel(cx,cz,r,length,front):
    n=14
    rings=[]
    for i in range(7):
        t=-length/2+length*i/6
        rr=r*(1+.1*cos(t/(length/2)*pi/2))
        rings.append([(cx+rr*cos(2*pi*k/n),t,cz+rr*sin(2*pi*k/n)) for k in range(n)])
    loft(rings,2)
    for t in (-.38,-.15,.15,.38):
        y=t*length
        rr=r*(1+.1*cos(y/(length/2)*pi/2))+.008
        loft([[(cx+rr*cos(2*pi*k/n),y+d,cz+rr*sin(2*pi*k/n)) for k in range(n)] for d in (-.016,.016)],4)
    y0=-length/2
    loft([[(cx+r*.92*cos(2*pi*k/n),y0-d,cz+r*.92*sin(2*pi*k/n)) for k in range(n)] for d in (0,.012)],3)
    for k in (-1,0,1):
        u=k*r*.34
        h=sqrt(max(0.,(r*.88)**2-u*u))
        block(cx+u,y0-.016,cz-h,.008,.006,2*h,15,0)
    diamond(cx,y0-.018,cz+r*.35,.032)
    if front:
        tube([(cx,y0,cz-r*.45),(cx,y0-.07,cz-r*.45),(cx,y0-.07,cz-r*.45-.07)],.016,6,5)
        lathe(cx,y0-.07,[(cz-r*.45,.022),(cz-r*.45+.03,.032),(cz-r*.45+.05,.012)],6,6)

def keg():
    """A rack of three kegs on a timber cradle: two below, one above, each
    with brass taps; the taps face the room."""
    start()
    for y in (-.17,.17):
        block(0,y,0,1.34,.08,.1,2,.012)
        for sgn in (-1,1):
            block(sgn*.34,y,.1,.36,.08,.08,2,.012)
        block(0,y,.1,.16,.08,.24,2,.012)
    for sgn in (-1,1):
        barrel(sgn*.34,.4,.27,.5,True)
    barrel(0,.86,.2,.44,True)
    for i in range(len(verts)):
        u,v,w=verts[i]
        verts[i]=(u,v+.035,w)
    return finish('Keg rack')

def basket():
    """A wicker basket of loaves with a green cloth and a tied flour sack,
    for a corner."""
    start()
    bx,by=-.1,.08
    lathe(bx,by,[(0,.16),(.02,.18),(.2,.23),(.22,.22)],3,12)
    for z in (.05,.1,.15,.2):
        lathe(bx,by,[(z,.18+.25*z),(z+.016,.18+.25*z)],2,12)
    tube([(bx-.2,by,.22),(bx,by,.42),(bx+.2,by,.22)],.016,2,5)
    for dx,dy in ((-.07,0),(.07,.04),(0,-.08),(.02,.08)):
        lathe(bx+dx,by+dy,[(.18,.06),(.23,.075),(.27,.045)],13,8)
    plate(bx,by-.23,.06,[(-.08,.15),(.08,.15),(.08,.03),(0,-.02),(-.08,.03)],.01,9)
    sx,sy=.2,-.17
    lathe(sx,sy,[(0,.12),(.06,.16),(.2,.15),(.28,.1),(.31,.05)],13,10)
    lathe(sx,sy,[(.3,.05),(.33,.05)],2,8)
    lathe(sx,sy,[(.33,.05),(.37,.08),(.39,.03)],13,8)
    diamond(sx,sy-.16,.14,.03)
    return finish('Bread basket')

parts=(tavern_wall(),tavern_low(),oven(),table(),bench(),keg(),basket())
import bmesh
for ob in parts:
    bm=bmesh.new(); bm.from_mesh(ob.data)
    bmesh.ops.recalc_face_normals(bm,faces=bm.faces)
    bm.to_mesh(ob.data); bm.free()
export=runpy.run_path(str(root/'tools/room_static.py'))['export']
export(out/'mesh/nexus-tavern.dat',b'KNTAVR01',[ob.name for ob in parts],512*1024)
start()
block(0,0,-.12,3,3,.12,0,0)
tiles=[finish(name,studio(name)) for name in ('herringbone','sill','barley')]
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

wall,low,bake,board,seat,cask,bread=parts
place(wall,-3,4.43); place(wall,0,4.43); place(wall,3,4.43)
for x in (-3,0,3):
    place(tiles[1],x,3,a=pi)
place(tiles[0],-3,0); place(tiles[2],0,0); place(tiles[0],3,0)
place(bake,0,0); place(board,3,0)
place(seat,-3,3.82); place(cask,0,3.82); place(bread,4.1,4.0); place(seat,3,3.82)
for x,y,z,p,c in [(-3,-4,7,1300,(1,.85,.65)),(4,4,6,900,(1,.8,.6))]:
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
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Tavern.blend'))
bpy.ops.render.render(write_still=True)
