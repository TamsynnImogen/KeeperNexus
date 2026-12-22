"""Fighting sand, a stone kerb edge, the chalk sun, pit masonry and the colosseum atlas."""
from pathlib import Path
import runpy
import numpy as np

common = runpy.run_path(str(Path(__file__).resolve().parents[1]/'room_pbr.py'),
                        init_globals={'room':'arena','seed':2121})
x,y,noise,ramp,write = (common[k] for k in ('x','y','noise','ramp','write'))

fine=noise(331)
grain=noise(141)
cloud=.57*noise(6)+.34*noise(16)+.18*noise(44)
pit=ramp(.69,1.37,grain+.3*fine)
wear=.11*cloud+.05*fine-.12*pit
SAND=np.array([206,160,104])
STONE=np.array([82,78,92])
PALE=np.array([150,146,152])
GOLD=np.array([226,176,64])
IRON=np.array([46,44,52])
CHALK=np.array([238,234,222])

def sand():
    """Compacted pale sand, raked into shallow diagonal ripples and scuffed."""
    ripple=np.sin((x*1.3+y)*64+2.*noise(5)+.8*noise(12))
    scuff=ramp(.55,1.2,noise(9)+.4*noise(30))
    grit=ramp(1.6,2.4,noise(256)+noise(200))
    tone=.9+.03*ripple*(1-scuff)+.45*wear-.06*scuff+.07*grit+.03*noise(80)
    colour=SAND*tone[...,None]
    colour+=np.array([-14,-10,-4])*grit[...,None]
    height=.35*ripple*(1-.7*scuff)+.4*cloud+.3*fine+.8*grit
    ao=.82+.1*ripple
    rough=.93+.04*grain
    return colour,height,ao,rough

def save(name,colour,height,ao,rough,metal=None):
    write(name,np.clip(colour/255,0,1),height,ao,rough,x*0. if metal is None else metal)

def bowtie(px,py,r):
    """Butterfly key mask centred at (px,py), long axis along x."""
    u,v=np.abs(x-px)/r,np.abs(y-py)/r
    return (u<1)&(v<.62)&(v<.2+.42*u)

colour,height,ao,rough=sand()
save('sand',colour,height,ao,rough)

# Kerb edge. Image rows near y=0 face the room boundary: dressed stone
# blocks out to y=.16, with gold butterfly keys at every other joint.
colour,height,ao,rough=sand()
metal=x*0.
kerb=y<.16
u=x*3.
block=np.floor(u)
fu=u-block
joint=np.minimum(np.minimum(fu,1-fu)/3.,np.minimum(y,.16-y))
lip=ramp(0,.016,joint)
tone=.62+.38*lip+wear+.08*np.sin(block*7.1)
colour=np.where(kerb[...,None],STONE*tone[...,None],colour)
chip=kerb&(ramp(.006,0,joint-.004+.004*fine)>.5)&(noise(23)>.3)
colour[chip]=PALE*.9
height=np.where(kerb,3.4*lip+.5*cloud+.3*fine-.6*pit+2.,height)
ao=np.where(kerb,.55+.42*lip,ao*(1-.4*np.exp(-((y-.16)/.012)**2)))
rough=np.where(kerb,.82+.06*grain,rough)
for jx in (1/3,2/3,0.,1.):
    key=bowtie(jx,.08,.035)
    colour[key]=GOLD*1.05
    height[key]+=2.5
    metal[key]=.95
    rough[key]=.35
save('kerb',colour,height,ao,rough,metal)

# Chalk sun at the centre of the pit, with a ring of iron studs.
colour,height,ao,rough=sand()
metal=x*0.
px,py=x-.5,y-.5
r=np.hypot(px,py)
a=np.arctan2(py,px)
rays=12
# Wavy flame-shaped rays that taper towards the tips.
phase=(a*rays/(2*np.pi)+.08*np.sin(r*26))%1.-.5
width=.42*np.clip((.4-r)/.24,0,1)**.7
ray=(r>.11)&(r<.4)&(np.abs(phase)<width)
ring=np.abs(r-.13)<.018
inner=np.abs(r-.43)<.004
chalk=ray|ring
dust=.7+.3*ramp(-.4,.8,noise(40)+.5*fine)
colour=np.where(chalk[...,None],colour+(CHALK-colour)*dust[...,None]*.85,colour)
colour=np.where(inner[...,None],colour*.55,colour)
height=np.where(chalk,height+.3,height)
gem=np.abs(px)/.045+np.abs(py)/.075<1
hollow=np.abs(px)/.03+np.abs(py)/.055<1
split=np.abs(px)<.006
diamond=gem&~(hollow&~split)
colour[diamond]=CHALK*.95
for k in range(16):
    t=k*2*np.pi/16
    d=np.hypot(px-.43*np.cos(t),py-.43*np.sin(t))
    stud=d<.017
    colour[stud]=IRON*(1.4-20*d[stud])[...,None]
    height[stud]=5.-120*d[stud]
    metal[stud]=.85
    rough[stud]=.45
    ao[stud]=.95
    ao*=1-.35*np.exp(-((d-.019)/.006)**2)
save('sun',colour,height,ao,rough,metal)

# Pit masonry: dressed dark courses with a terracotta string course.
rows=4
v=y*rows
row=np.floor(v)
uu=x*2+.5*(row%2)
col=np.floor(uu)
fu,fv=uu-col,v-row
joint=np.minimum(np.minimum(fu,1-fu)/2,np.minimum(fv,1-fv)/rows)
key=(col*7.3+row*13.1)%1.
lip=ramp(.003,.016,joint+.002*cloud)
tone=.6+.4*lip+wear+.1*np.sin(key*53.)
terra=row==1
base=np.where(terra[...,None],np.array([176,96,62]),STONE)
colour=base*tone[...,None]
colour=np.where((joint<.003)[...,None],np.array([30,28,32])*(1+wear)[...,None],colour)
height=3.*lip+.5*cloud+.25*fine-.6*pit
save('masonry',colour,height,.55+.43*lip,.86+.05*grain)

# Dark stone, dark stone alternate, pale stone, black iron, oak, light oak,
# scarlet cloth, red-painted timber, bronze, gold, owner lacquer, hemp rope,
# terracotta, laurel relief, recess shadow and chalk.
palette=[(78,74,88),(60,58,70),(150,146,152),(40,40,46),
         (110,74,42),(170,120,70),(186,32,30),(150,42,34),
         (182,132,62),(232,182,70),(226,222,214),(176,146,96),
         (186,98,60),(156,156,166),(18,16,20),(232,228,216)]
slot=(4*x).astype(int)+4*(3-(4*y).astype(int))
metal=np.isin(slot,[3,8,9])
wood=np.isin(slot,[4,5,7])
cloth=np.isin(slot,[6,11])
fibre=noise(18,9.)*.6+noise(47,7.)*.3+.2*fine
weave=noise(256,1.)*.5+noise(256,1.)*.5
tone=wear+np.where(wood,.2*fibre,np.where(cloth,.09*weave,.06*grain))
height=np.where(cloth,.16*weave+.12*cloud,.74*cloud+.28*fine-.6*pit+.5*fibre*wood)
write('colosseum',np.array(palette)[slot]/255*(1+tone)[...,None],height*(1-.6*metal),
      .95-.2*pit,np.where(cloth,.93,.78-.42*metal+.05*grain),.93*metal)
