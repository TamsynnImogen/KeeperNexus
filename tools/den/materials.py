"""Packed den dirt, a sunken log edge, the moss sleeping hollow and the den atlas."""
from pathlib import Path
import runpy
import numpy as np

common = runpy.run_path(str(Path(__file__).resolve().parents[1]/'room_pbr.py'),
                        init_globals={'room':'den','seed':2221})
x,y,noise,ramp,write = (common[k] for k in ('x','y','noise','ramp','write'))

fine=noise(331)
grain=noise(141)
cloud=.57*noise(6)+.34*noise(16)+.18*noise(44)
pit=ramp(.69,1.37,grain+.3*fine)
wear=.11*cloud+.05*fine-.12*pit
DIRT=np.array([124,82,52])
PEBBLE=np.array([112,98,86])
BARK=np.array([86,56,34])
WOOD=np.array([150,104,62])
MOSS=np.array([92,112,40])

def save(name,colour,height,ao,rough,metal=None):
    write(name,np.clip(colour/255,0,1),height,ao,rough,x*0. if metal is None else metal)

def dirt():
    """Soft packed umber dirt, scuffed by claws, with scattered pebbles."""
    clod=noise(22)+.5*noise(60)
    scratch=np.abs(np.sin((x*.9-y*.4)*70+3*noise(7)))
    claws=ramp(.97,1.,scratch)*ramp(.4,1.1,noise(5))
    tone=.92+.6*wear+.06*clod-.12*claws+.05*noise(90)
    colour=DIRT*tone[...,None]
    height=.6*cloud+.35*fine+.2*clod-.5*claws
    ao=.86-.12*claws
    rough=.95+.03*grain
    # Pebbles: small rounded stones sitting proud of the dirt.
    rng=np.random.default_rng(2222)
    for _ in range(46):
        px,py,r=rng.random(),rng.random(),.006+.014*rng.random()**2
        for ox in (-1,0,1):
            for oy in (-1,0,1):
                d=np.hypot((x-px-ox)/1.,(y-py-oy)*1.25)/r
                stone=d<1
                if not stone.any(): continue
                colour[stone]=PEBBLE*(.6+.5*(1-d[stone]**2)**.5+.15*rng.random())[...,None]
                height[stone]+=4*(1-d[stone]**2)**.5
                ao[stone]=.95
                rough[stone]=.7
                ao*=1-.3*np.exp(-((d-1.15)/.15)**2)
    return colour,height,ao,rough

colour,height,ao,rough=dirt()
save('dirt',colour,height,ao,rough)

# Sunken log edge. Image rows near y=0 face the room boundary: a split log
# lies along the edge out to y=.17, cut into lengths, sunk in the dirt.
colour,height,ao,rough=dirt()
band=y<.17
v=np.clip(y/.17,0,1)
roundness=np.sqrt(np.clip(1-(2*v-1)**2,0,1))
u=x*2.
seg=np.floor(u)
fu=u-seg
end=np.minimum(fu,1-fu)
bark=.72+.22*np.abs(np.sin(v*38+seg*1.7+6*noise(30,.25)+2*noise(9)))+.1*noise(120)
tone=bark*(.62+.45*roundness)
logc=BARK*tone[...,None]
# Cut ends show pale wood with growth rings.
cut=end<.035
rings=.8+.2*np.sin(np.hypot(end*30,(v-.5)*6)*14)
logc=np.where(cut[...,None],WOOD*rings[...,None]*(.75+.3*roundness)[...,None],logc)
colour=np.where(band[...,None],logc,colour)
height=np.where(band,6.*roundness-3.*(end<.012)+.4*fine,height)
ao=np.where(band,.5+.48*roundness*ramp(0,.02,end),ao*(1-.45*np.exp(-((y-.17)/.015)**2)))
rough=np.where(band,.88+.05*grain,rough)
# Moss creeping out from the log.
creep=(np.abs(y-.17)<.05)&(noise(15)+.5*fine>.55)
colour[creep]=(MOSS*(.8+.3*noise(200)[creep,None]))
height[creep]+=.8
save('logedge',colour,height,ao,rough)

# Sleeping hollow: a dished bed of moss, with a huge paw print pressed into it.
colour,height,ao,rough=dirt()
px,py=x-.5,y-.5
r=np.hypot(px,py*1.05)
dish=np.clip(1-r/.47,0,1)
mossy=(r<.44+.04*noise(9))
tuft=.45*noise(70)+.35*noise(140)+.2*noise(30)
mosscol=MOSS*(.72+.45*tuft+.2*wear)[...,None]
colour=np.where(mossy[...,None],mosscol,colour)
height=np.where(mossy,1.4*tuft+.4*cloud,height)-2.5*dish
ao=np.where(mossy,.7+.25*tuft,ao)*(1-.25*dish)
rough=np.where(mossy,.97,rough)
def ellipse(cx,cy,rx,ry,a=0.):
    dx,dy=x-cx,y-cy
    c,s=np.cos(a),np.sin(a)
    return ((dx*c+dy*s)/rx)**2+((-dx*s+dy*c)/ry)**2
# Image y grows upwards: the heel pad sits low, the four toes above it.
pad=np.minimum.reduce([ellipse(.5,.4,.13,.085),ellipse(.43,.36,.07,.06),ellipse(.57,.36,.07,.06)])
toes=[ellipse(.5+.2*np.sin(t),.43+.21*np.cos(t),.052,.068,-t) for t in (-1.2,-.42,.42,1.2)]
print_mask=pad<1
for t in toes: print_mask|=t<1
edge=np.minimum(pad,np.minimum.reduce(toes))
colour=np.where(print_mask[...,None],DIRT*(.62+.12*cloud)[...,None],colour)
height=np.where(print_mask,height-2.5+.4*fine,height)
ao=np.where(print_mask,.62,ao*(1-.3*np.exp(-((edge-1.05)/.12)**2)))
save('hollow',colour,height,ao,rough)

# Black basalt, basalt alternate, umber rock, black iron, dark timber, light
# timber, ivory tusk, bone, moss, gold, owner colour, hemp rope, shaggy fur,
# green hide, recess shadow and trough water.
palette=[(58,54,62),(76,70,78),(118,84,58),(38,38,42),
         (92,58,34),(150,102,60),(232,220,190),(212,196,160),
         (90,110,40),(222,170,62),(226,222,214),(178,148,98),
         (176,150,112),(84,100,52),(16,14,14),(70,110,96)]
slot=(4*x).astype(int)+4*(3-(4*y).astype(int))
metal=np.isin(slot,[3,9])
wood=np.isin(slot,[4,5])
soft=np.isin(slot,[8,11,12,13])
ivory=np.isin(slot,[6,7])
fibre=noise(18,9.)*.6+noise(47,7.)*.3+.2*fine
hair=noise(256,1.)*.5+noise(256,1.)*.5
tone=wear+np.where(wood,.22*fibre,np.where(soft,.14*hair,np.where(ivory,.08*fibre,.07*grain)))
height=np.where(soft,.3*hair+.12*cloud,.74*cloud+.28*fine-.6*pit+.5*fibre*wood)
rough=np.where(soft,.96,np.where(ivory,.5,np.where(slot==15,.15,.8-.42*metal+.05*grain)))
write('denkit',np.array(palette)[slot]/255*(1+tone)[...,None],height*(1-.6*metal),
      .95-.2*pit,rough,.93*metal)
