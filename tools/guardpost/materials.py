"""Watch-station slate pavers, a battlemented edge band, the steel eye badge and the watch atlas."""
from pathlib import Path
import runpy
import numpy as np

common = runpy.run_path(str(Path(__file__).resolve().parents[1]/'room_pbr.py'),
                        init_globals={'room':'guardpost','seed':6160})
x,y,noise,ramp,write,studio_material,rng = (common[k] for k in
    ('x','y','noise','ramp','write','studio_material','rng'))

fine=noise(327)
grain=noise(139)
cloud=.57*noise(6)+.34*noise(16)+.18*noise(44)
pit=ramp(.69,1.37,grain+.3*fine)
wear=.118*cloud+.061*fine-.152*pit
fibre=noise(18,9.)*.6+noise(47,7.)*.3+.2*fine
px,py=x-.5,y-.5
a,b=abs(px),abs(py)
d=.5-np.maximum(a,b)
SLATE=np.array([88,94,116])
PALE=np.array([158,160,170])
BRASS=np.array([212,160,62])
STEEL=np.array([178,182,192])
IRON=np.array([52,52,60])

def pavers(rows,seed=0.):
    """Random-width slate pavers laid in rows of uneven height."""
    edges=np.array(rows)
    r=np.searchsorted(edges,y,side='right')-1
    r=np.clip(r,0,len(edges)-2)
    lo,hi=edges[r],edges[r+1]
    # Each row gets its own joint positions.
    cuts=[np.sort(np.concatenate(([0.,1.],rng.uniform(.12,.88,2+(k%2))))) for k in range(len(edges)-1)]
    left=np.zeros_like(x); right=np.ones_like(x); key=np.zeros_like(x)
    for k,c in enumerate(cuts):
        m=r==k
        i=np.clip(np.searchsorted(c,x[m],side='right')-1,0,len(c)-2)
        left[m]=c[i]; right[m]=c[i+1]; key[m]=(k*.37+i*.61+seed)%1.
    joint=np.minimum(np.minimum(x-left,right-x),np.minimum(y-lo,hi-y))+.004*cloud-.006*pit
    lip=ramp(0,.02,joint)
    chip=ramp(.005,0,joint-.007+.005*fine)*ramp(.2,.6,noise(23))
    tone=.22*np.sin(key*53.)+.08*np.cos(key*91.)
    colour=SLATE*(.45+.55*lip+wear+.14*tone)[...,None]
    colour+=(PALE-colour)*(.4*chip)[...,None]
    height=3.4*lip+.55*cloud+.24*fine-.6*pit+.25*tone
    ao=.55+.42*lip
    return colour,height,ao

def butterflies(colour,height,metal):
    """Brass butterfly keys across the slab joint at the middle of each side."""
    along=np.minimum(a,b)
    bow=np.maximum(abs(d-.022)-(.005+.38*along),along-.03)
    brass=bow<0
    colour[brass]=(BRASS*(.85+wear+.25*ramp(-.006,0,bow))[...,None])[brass]
    height[brass]+=2.6
    metal[brass]=.92
    return brass

def save(name,colour,height,ao,metal,gloss=None):
    rough=np.where(metal>0,.36+.1*fine,.84+.06*grain) if gloss is None else gloss
    write(name,np.clip(colour/255,0,1),height,ao,rough,metal)

colour,height,ao=pavers([0.,.24,.47,.74,1.])
metal=x*0.
save('pavers',colour,height,ao,metal)

# Edge band. Image rows near y=0 face the outside of the post: a raised
# coping with merlons and machicolation slots, then pavers inward.
colour,height,ao=pavers([0.,.3,.62,1.],.29)
cope=y<.2
merlon=cope&(y<.11)&((x*6.)%1.<.66)
slot=cope&(y<.11)&~merlon
lipc=ramp(0,.012,np.minimum(.2-y,np.minimum((x*6.)%1.,1-(x*6.)%1.)/6.))
colour=np.where(cope[...,None],SLATE*1.12*(.7+.3*lipc+wear)[...,None],colour)
height=np.where(cope,5.+1.5*lipc+.4*cloud,height)
colour=np.where(merlon[...,None],SLATE*1.22*(.75+.25*ramp(0,.01,np.minimum((x*6.)%1.,.66-(x*6.)%1.)/6.)+wear)[...,None],colour)
height=np.where(merlon,8.+.4*cloud,height)
colour=np.where(slot[...,None],np.array([44,46,58])*(1+wear+.3*ramp(.0,.1,y))[...,None],colour)
height=np.where(slot,2.+8*y,height)
ao=np.where(slot,.35,np.where(cope,.8,ao))
shadow=np.exp(-((y-.2)/.012)**2)
colour*=(1-.5*shadow)[...,None]
ao*=1-.4*shadow
metal=x*0.
save('rampart',colour,height,ao,metal)

# Watchful eye: a chamfered octagonal plinth with a steel almond eye.
colour,height,ao=pavers([0.,.33,.66,1.],.61)
oct=np.maximum(np.maximum(a,b),(a+b)/1.38)
plate=oct<.34
pl=ramp(0,.03,.34-oct)
colour=np.where(plate[...,None],SLATE*1.06*(.62+.38*pl+wear)[...,None],colour)
height=np.where(plate,3.+3.*pl+.4*cloud,height)
groove=np.exp(-((oct-.255)/.006)**2)
colour*=(1-.45*groove)[...,None]
height-=1.4*groove
# A horizontal almond eye inside a steel diamond, as on the reference badge.
u,v=px,py
lens=abs(v)<.11*np.sqrt(np.clip(1-(u/.2)**2,0,1))
rim=lens&~(abs(v)<.09*np.sqrt(np.clip(1-(u/.18)**2,0,1)))
iris=np.hypot(u,v)<.07
pupil=(abs(u)<.017*np.sqrt(np.clip(1-(v/.065)**2,0,1)))&iris
diamond=(a/.24+b/.24<1)&~(a/.205+b/.205<1)
metal=x*0.
for m,c,h,s in ((diamond,STEEL*.85,6.,.9),(lens,np.array([132,136,148]),6.5,.3),(rim,STEEL,7.5,.95),(iris,STEEL*.7,7.,.95),(pupil,IRON,8.5,.9)):
    colour[m]=(c*(.9+wear+.15*np.cos(np.arctan2(py,px)*2))[...,None])[m]
    height[m]=h
    metal[m]=s
for cx,cy in ((0,.15),(0,-.15)):
    stud=np.hypot(px-cx,py-cy)<.016
    colour[stud]=STEEL; height[stud]=7.; metal[stud]=.9
butterflies(colour,height,metal)
save('eye',colour,height,ao,metal)

# Slate, pale stone, black iron, dark oak, weathered oak, hemp rope, teal
# cloth, steel, brass, owner colour, forged iron, bell bronze, ember, flame
# and white linen.
palette=[(88,94,116),(112,118,140),(160,160,168),(46,44,52),
         (104,62,34),(146,96,56),(190,160,104),(30,84,88),
         (174,178,188),(212,160,62),(226,222,214),(72,70,80),
         (196,150,64),(255,140,40),(255,196,96),(232,228,216)]
slot=(4*x).astype(int)+4*(3-(4*y).astype(int))
metal=np.isin(slot,[2,3,8,9,11,12])&(slot!=2)
wood=np.isin(slot,[4,5])
cloth=np.isin(slot,[7,10,15])
rope=slot==6
weave=noise(256,1.)*.5+noise(256,1.)*.5
twist=np.sin((x+y)*140.+3*noise(40))
tone=wear+np.where(wood,.24*fibre,np.where(cloth,.09*weave,np.where(rope,.16*twist,.06*grain)))
height=np.where(cloth,.16*weave+.12*cloud,np.where(rope,.9*twist,.74*cloud+.28*fine-.6*pit+.5*fibre*wood))
write('watch',np.array(palette)[slot]/255*(1+tone)[...,None],height*(1-.6*metal),
      .95-.2*pit,np.where(np.isin(slot,[13,14]),.2,np.where(cloth,.93,.8-.42*metal+.05*grain)),.93*metal)
