"""Green and jet checker marble, a gilt diamond border, the wheel mosaic and the casino atlas."""
from pathlib import Path
import runpy
import numpy as np

common = runpy.run_path(str(Path(__file__).resolve().parents[1]/'room_pbr.py'),
                        init_globals={'room':'casino','seed':2525})
x,y,noise,ramp,write = (common[k] for k in ('x','y','noise','ramp','write'))

fine=noise(331)
grain=noise(141)
cloud=.57*noise(6)+.34*noise(16)+.18*noise(44)
pit=ramp(.69,1.37,grain+.3*fine)
wear=.08*cloud+.04*fine-.08*pit
GREEN=np.array([34,92,58])
JET=np.array([22,24,28])
GOLD=np.array([222,176,72])
RUBY=np.array([170,22,40])
IVORY=np.array([232,220,190])

def save(name,colour,height,ao,rough,metal=None):
    write(name,np.clip(colour/255,0,1),height,ao,rough,x*0. if metal is None else metal)

def marble_veins(scale,seed_shift):
    """Thin pale veins: the zero crossings of warped noise."""
    v=noise(5+seed_shift)*1.4+noise(13+seed_shift)*.6+noise(37)*.25
    return np.exp(-(np.abs(np.sin(v*scale))/.07)**2)

def checker():
    """Four by four polished squares of bottle-green and jet marble."""
    n=4
    u,v=x*n,y*n
    cx,cy=np.floor(u),np.floor(v)
    green=((cx+cy)%2)==0
    fu,fv=u-cx,v-cy
    joint=np.minimum(np.minimum(fu,1-fu),np.minimum(fv,1-fv))
    lip=ramp(.0,.04,joint)
    veins=marble_veins(6.,0)
    base=np.where(green[...,None],GREEN*(.9+.25*cloud)[...,None],JET*(1+.5*cloud)[...,None])
    vein=np.where(green[...,None],np.array([150,200,160]),np.array([110,112,120]))
    colour=base+(vein-base)*(.55*veins)[...,None]
    colour=colour*(.82+.18*lip)[...,None]*(1+wear)[...,None]
    colour=np.where((joint<.012)[...,None],np.array([10,10,12]),colour)
    height=1.4*lip+.08*cloud
    return colour,height,.62+.36*lip,.18+.1*grain+.25*(1-lip),x*0.

colour,height,ao,rough,metal=checker()
save('checker',colour,height,ao,rough,metal)

# Border. Image rows near y=0 face the room boundary: a gilt band with
# alternating raised ruby and ivory diamonds between two gold fillets, out to
# y=.17. The shader draws this band within .18 of an exposed edge.
colour,height,ao,rough,metal=checker()
band=y<.17
colour=np.where(band[...,None],np.array([40,30,24])*(1+.3*cloud)[...,None],colour)
height=np.where(band,.6+.1*cloud,height)
rough=np.where(band,.5,rough)
for y0,w in ((.012,.01),(.158,.01)):
    f=np.abs(y-y0)<w
    colour[f]=GOLD*(1+.12*noise(60)[f,None]); metal[f]=.95; height[f]+=1.6; rough[f]=.3
cells=10
cell=np.floor(x*cells)
cxp=(cell+.5)/cells
d=np.abs(x-cxp)*cells/.42+np.abs(y-.085)/.06
gem=d<1
ruby=(cell%2)==0
facet=1-d
colour=np.where((gem&ruby)[...,None],RUBY*(.7+.7*facet)[...,None],colour)
colour=np.where((gem&~ruby)[...,None],IVORY*(.8+.25*facet)[...,None],colour)
height=np.where(gem,1.2+1.6*facet,height)
rough=np.where(gem,np.where(ruby,.15,.4),rough)
rim=(d>=1)&(d<1.22)
colour[rim]=GOLD; metal[rim]=.95; height[rim]+=1.2; rough[rim]=.3
ao=ao*(1-.35*np.exp(-((y-.17)/.008)**2))
save('border',colour,height,ao,rough,metal)

# Wheel mosaic: eight gold spokes and a gold rim with ruby studs, round a cut ruby hub.
colour,height,ao,rough,metal=checker()
px,py=x-.5,y-.5
r=np.hypot(px,py)
a=np.arctan2(py,px)
ring=(np.abs(r-.36)<.022)|(np.abs(r-.3)<.008)
spoke=(np.abs(np.sin(a*4))*r<.014)&(r<.36)&(r>.07)
hubrim=np.abs(r-.075)<.014
gold=ring|spoke|hubrim
colour[gold]=GOLD*(1+.12*noise(60)[gold,None]); metal[gold]=.95; height[gold]+=1.8; rough[gold]=.28
hub=r<.062
colour[hub]=RUBY*(.7+.7*(1-r[hub]/.062))[:,None]; height[hub]+=2.4; rough[hub]=.12
for k in range(8):
    t=k*np.pi/4
    sx,sy=.5+.36*np.cos(t),.5+.36*np.sin(t)
    d=np.abs(x-sx)/.026+np.abs(y-sy)/.036
    g=d<1
    colour[g]=RUBY*(.7+.6*(1-d[g]))[:,None]; metal[g]=0; height[g]+=2.6; rough[g]=.12
    o=(d>=1)&(d<1.35)
    colour[o]=GOLD; metal[o]=.95; height[o]+=1.8
# The wheel's darker inner field.
inner=(r<.29)&~gold&~hub
colour[inner]=colour[inner]*.85
save('wheel',colour,height,ao,rough,metal)

# Jet stone, jet alternate, dark carved hardwood, mahogany, dark iron, brass,
# gold, bright gold, ruby glass, green velvet, owner colour, green felt,
# ivory, red pocket, black pocket and recess shadow.
palette=[(34,34,40),(48,46,54),(70,36,24),(110,52,32),
         (40,38,40),(196,150,70),(222,176,72),(250,210,110),
         (200,24,44),(30,96,54),(226,222,214),(36,112,62),
         (236,226,200),(176,26,30),(20,20,22),(10,8,8)]
slot=(4*x).astype(int)+4*(3-(4*y).astype(int))
metal=np.isin(slot,[4,5,6,7])
wood=np.isin(slot,[2,3])
cloth=np.isin(slot,[9,11])
stone=np.isin(slot,[0,1])
fibre=noise(18,9.)*.6+noise(47,7.)*.3+.2*fine
weave=noise(256,1.)*.5+noise(256,1.)*.5
veins=marble_veins(7.,3)
tone=wear+np.where(wood,.2*fibre,np.where(cloth,.1*weave,.07*grain))+np.where(stone,.6*veins,0.)
height=np.where(cloth,.2*weave+.14*cloud,.74*cloud+.28*fine-.6*pit+.5*fibre*wood)
rough=np.where(cloth,.92,np.where(metal,.26,np.where(stone,.3,np.where(slot==8,.1,.7+.05*grain))))
write('casinokit',np.array(palette)[slot]/255*(1+tone)[...,None],height*(1-.6*metal),
      .95-.2*pit,rough,.93*metal)
