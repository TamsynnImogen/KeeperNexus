"""Sage ceramic tiles, a copper drain edge, an amber glass grate and the glassworks atlas."""
from pathlib import Path
import runpy
import numpy as np

common = runpy.run_path(str(Path(__file__).resolve().parents[1]/'room_pbr.py'),
                        init_globals={'room':'alchemy','seed':2020})
x,y,noise,ramp,write = (common[k] for k in ('x','y','noise','ramp','write'))

fine=noise(331)
grain=noise(141)
cloud=.57*noise(6)+.34*noise(16)+.18*noise(44)
craze=np.abs(noise(90))<.035
pit=ramp(.69,1.37,grain+.3*fine)
wear=.11*cloud+.05*fine-.12*pit
SAGE=np.array([118,136,104])
GROUT=np.array([34,36,38])
COPPER=np.array([190,104,58])
IRON=np.array([44,44,52])
BRASS=np.array([214,160,60])
AMBER=np.array([238,150,30])

def tiles(cols=3,rows=3,lo=0.,hi=1.,seed=0):
    """Square glazed tiles with dark grout, one tile to a subtile."""
    u=x*cols
    col=np.floor(u)
    v=(y-lo)/(hi-lo)*rows
    row=np.floor(v)
    fu,fv=u-col,v-row
    joint=np.minimum(np.minimum(fu,1-fu)/cols,np.minimum(fv,1-fv)*(hi-lo)/rows)
    key=(col*7.3+row*13.1+seed)%1.
    tone=.22*np.sin(key*53.)+.08*np.cos(key*91.)
    lip=ramp(.006,.02,joint+.002*cloud)
    glaze=(.62+.38*lip+wear+.14*tone)*(1-.18*craze)
    colour=SAGE*glaze[...,None]
    # A paler glaze pools towards each tile's centre.
    colour+=np.array([30,34,22])*(ramp(.02,.12,joint)*.6)[...,None]
    colour=np.where((joint<.006)[...,None],GROUT*(1+wear)[...,None],colour)
    height=2.8*lip+.35*cloud+.12*fine-.5*pit
    ao=.55+.43*lip
    rough=np.where(joint<.006,.92,.42+.14*grain+.2*craze)
    return colour,height,ao,rough

def save(name,colour,height,ao,rough,metal=None):
    write(name,np.clip(colour/255,0,1),height,ao,rough,x*0. if metal is None else metal)

colour,height,ao,rough=tiles()
save('tiles',colour,height,ao,rough)

# Drain edge. Image rows near y=0 face the room boundary, and the band ends
# at the first grout line, a third of the slab in.
colour,height,ao,rough=tiles(seed=.43)
strip=(y>.05)&(y<.29)
metal=x*0.
colour=np.where(strip[...,None],COPPER*(.78+wear+.12*noise(60))[...,None],colour)
height=np.where(strip,2.2+.3*fine,height)
rough=np.where(strip,.34+.08*grain,rough)
metal=np.where(strip,.9,metal)
# Bevelled rails along both edges and two rows of round perforations.
rail=strip&((y<.075)|(y>.265))
colour[rail]*=1.18
height[rail]+=1.4
for cy0 in (.135,.205):
    px=((x+(.5/15 if cy0>.17 else 0))*15)%1.-.5
    hole=strip&(np.hypot(px/15,(y-cy0))<.021)
    colour[hole]=np.array([16,14,12])
    height[hole]=-1.6
    ao[hole]=.18
    rough[hole]=.9
    metal[hole]=0
# Rivets at the ends of each plate.
for e in np.arange(0,1.001,1/3):
    for ry in (.062,.278):
        r=np.hypot(((x-e+.5)%1-.5),y-ry)
        dot=r<.0085
        colour[dot]=BRASS
        height[dot]+=2.4-200*r[dot]
        metal[dot]=.95
groove=np.exp(-((y-.05)/.004)**2)+np.exp(-((y-.29)/.004)**2)
colour*=(1-.55*groove)[...,None]
ao*=1-.4*groove
save('drain',colour,height,ao,rough,metal)

# Circular grate: an iron ring, four amber glass panes round an iron cross
# and a brass split diamond. The tiles are cut diagonally from each corner.
colour,height,ao,rough=tiles(2,2,seed=.81)
px,py=x-.5,y-.5
r=np.hypot(px,py)
diag=np.minimum(np.abs(px-py),np.abs(px+py))/np.sqrt(2)
cut=(diag<.006)&(r>.3)
colour[cut]=GROUT
height[cut]-=2
metal=x*0.
ring=(r>.25)&(r<.31)
glass=r<=.25
colour=np.where(ring[...,None],IRON*(1.2+wear+.3*np.cos(np.arctan2(py,px)*24))[...,None],colour)
height=np.where(ring,3.8+1.2*ramp(.25,.28,r)*ramp(.31,.28,r),height)
rough=np.where(ring,.5,rough)
metal=np.where(ring,.8,metal)
# The cross arms are a four-pointed iron star, wide at the hub.
arm=np.minimum(np.abs(px),np.abs(py))<.022+.11*np.clip(.25-np.maximum(np.abs(px),np.abs(py)),0,1)
star=glass&arm
pane=glass&~arm
sparkle=.5+.5*noise(30)
colour=np.where(pane[...,None],AMBER*(.7+.35*sparkle+.25*ramp(.25,.05,r))[...,None],colour)
# Lead came breaks each pane into shards.
came=pane&(np.abs(r-.17)<.007)
colour[came]=IRON*1.3
height=np.where(pane,1.2+.4*sparkle,height)
height[came]=2.2
rough=np.where(pane,.04,rough)
rough[came]=.6
colour=np.where(star[...,None],IRON*(1.15+wear)[...,None],colour)
height=np.where(star,4.2,height)
rough=np.where(star,.55,rough)
metal=np.where(star,.8,metal)
gem=np.abs(px)/.05+np.abs(py)/.085<1
split=gem&(np.abs(px)<.008)
colour[gem]=BRASS*1.08
colour[split]=GROUT
height[gem]=6.0-40*np.abs(px[gem])
rough[gem]=.3
metal[gem]=.95
for k in range(4):
    a=np.pi/4+k*np.pi/2
    rr=np.hypot(px-.28*np.cos(a),py-.28*np.sin(a))
    dot=rr<.016
    colour[dot]=BRASS
    height[dot]=5.2-60*rr[dot]
    metal[dot]=.95
    rough[dot]=.3
ao=np.where(glass|ring,.95,ao*(1-.3*np.exp(-((r-.31)/.01)**2)))
save('grate',colour,height,ao,rough,metal)

# Basalt, dark basalt, pale stone, black iron, dark oak, light oak,
# hammered copper, polished copper, brass, gold, owner lacquer,
# chartreuse brew, peacock glass, coals, flame and amethyst glass.
palette=[(58,62,78),(40,42,54),(148,146,150),(38,38,46),
         (84,56,38),(150,104,62),(178,96,52),(214,130,74),
         (204,150,58),(236,186,72),(226,222,214),(176,232,46),
         (36,168,170),(150,44,16),(255,176,64),(168,52,186)]
slot=(4*x).astype(int)+4*(3-(4*y).astype(int))
metal=np.isin(slot,[3,6,7,8,9])
wood=np.isin(slot,[4,5])
glass=np.isin(slot,[11,12,15])
fibre=noise(18,9.)*.6+noise(47,7.)*.3+.2*fine
# Hammer dimples on the cauldron copper.
cell=noise(64)
dimple=np.where(slot==6,.5*np.abs(np.sin(cell*9.)),0)
tone=wear+np.where(wood,.22*fibre,np.where(glass,.12*noise(20),.06*grain))-.2*dimple
height=np.where(glass,.1*cloud,.74*cloud+.28*fine-.6*pit+.5*fibre*wood+1.5*dimple)
write('glassworks',np.array(palette)[slot]/255*(1+tone)[...,None],height*(1-.6*metal),
      .95-.2*pit,np.where(glass,.08,.78-.42*metal+.05*grain),.93*metal)
