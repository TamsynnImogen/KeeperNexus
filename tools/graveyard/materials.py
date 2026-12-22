"""Damp earth, chipped grave borders, carved ledgers and mossy limestone."""
from pathlib import Path
import runpy
import numpy as np

common = runpy.run_path(str(Path(__file__).resolve().parents[1]/'room_pbr.py'),
                        init_globals={'room':'graveyard','seed':3411})
x,y,noise,ramp,write,studio_material,rng = (common[k] for k in
    ('x','y','noise','ramp','write','studio_material','rng'))

fine=noise(349)
grain=noise(144)
cloud=.54*noise(6)+.33*noise(15)+.19*noise(41)
pit=ramp(.7,1.39,grain+.32*fine)
wear=.134*cloud+.076*fine-.184*pit
a,b=abs(x-.5),abs(y-.5)
d=.5-np.maximum(a,b)
along=np.minimum(a,b)
height=cloud*2.7+grain*.34+.38*fine-.71*pit
ao=.89-.19*pit+.067*cloud
rough=.91+.044*grain
metal=x*0.
soil=np.array([86,65,56])*(1.+wear+.135*grain+.12*noise(43,.34))[...,None]
# Scattered shale in irregular beds with a sloping bevel and contact dirt.
for count,size in ((4,.23),(11,.15)):
    offset=rng.uniform(.27,.73,(count,count,3))
    idx=offset[(x*count).astype(int),(y*count).astype(int)]
    u=x*count%1-idx[:,:,0]
    v=y*count%1-idx[:,:,1]
    angle=idx[:,:,2]*3.14
    f=np.cos(angle)*u+np.sin(angle)*v
    g=-np.sin(angle)*u+np.cos(angle)*v
    radius=np.maximum(abs(f)*.91+abs(g)*.59,1.58*abs(g)+.22*abs(f))
    depth=size*(.3+idx[:,:,2])-radius+.015*cloud+.006*grain
    lip=ramp(.0,.045,depth)
    soil*=1-.27*ramp(-.045,.0,depth)[...,None]
    shale=[83,78,78]*(.86+wear+.28*idx[:,:,2]-.4*g+.34*(1.-lip))[...,None]
    soil=np.where((depth>0)[...,None],shale,soil)
    height+=lip*3.22
    ao-=.18*ramp(-.055,.0,depth)*(1-lip)

def overlay(mask,colour,relief,gloss=.71,conduct=.0):
    soil[mask]=colour[mask]
    for dst,value in ((height,relief),(ao,.95),(rough,gloss),(metal,conduct)):
        dst[mask]=np.broadcast_to(value,x.shape)[mask]

def stone(distance,colour,top):
    lip=ramp(0,.015,distance)
    overlay(distance>-.006,colour*(.27+.69*lip+.28*np.exp(-((distance-.011)/.007)**2)+wear)[...,None],
            top*lip+.41*cloud+.29*fine-.46*pit,.69+.08*grain)

moss=ramp(.38,1.14,cloud+.29*grain+.24*fine+2.8*(.17-d))
leaf=np.array([97,103,44])*(1.+.29*grain+.16*fine)[...,None]
def save(name):
    mix=moss*ramp(.01,.061,d)
    write(name,(soil+(leaf-soil)*mix[...,None])/255,height+mix*1.53,ao,rough,metal)

# Six chipped stones along each side with mitred end joints.
bond=.0833-abs((along+.0833)%(.1666)-.0833)
joint=np.minimum(bond,abs(.5-along-d))-.002
stone(np.minimum(np.minimum(d,.056-d),joint)+.003*cloud-.009*pit,[135,117,94],4.8)
save('loam')
rail=np.minimum(.024-abs(d-.102),.1-abs((along+.1)%.2-.1))
stone(rail-.001+.003*grain,[87,81,81],5.1)
badge=abs(d-.102)+along
stone(.082-badge,[148,131,108],5.44)
stone(.053-badge,[58,48,45],5.83)
stone(.028-badge,[185,157,112],6.01)
save('plot')
# A horizontal tomb slab with an ogival crown and inset inscription.
def ogive(half,depth):
    return np.minimum(np.minimum(half-a,.381-b),depth-(.5-y)-.8*a)
outer=ogive(.242,.413)+.003*cloud-.012*pit
stone(outer,[150,132,112],6.6)
stone(outer-.028,[58,51,51],4.7)
stone(outer-.042,[125,110,92],5.43)
incision=abs(y-.724)+1.66*a
stone(.074-incision,[62,52,52],4.76)
stone(.035-incision,[157,136,111],5.3)
save('ledger')

palette=[(49,47,56),(81,78,84),(145,130,118),(207,188,153),
         (69,73,31),(104,113,53),(65,44,34),(93,64,43),
         (47,37,35),(179,111,48),(184,33,28),(224,173,94),
         (162,217,191),(245,215,155),(255,149,42),(27,23,29)]
slot=(4*x).astype(int)+4*(3-(4*y).astype(int))
metal=np.isin(slot,[8,9,11])
green=np.isin(slot,[4,5])
grainy=grain*.11*green+noise(45,.15)*.13*np.isin(slot,[6,7])
colour=np.array(palette)[slot]/255*(1.+wear+grainy+.052*grain)[...,None]
write('masonry',colour,.74*cloud+.31*fine-.65*pit+grainy,.94-.18*pit,.735-.34*metal+.06*grain,.924*metal)
