"""Damp oak decks, heat-crazed basalt causeways and the shared bridge fittings atlas.

Texture x runs west to east and texture y south to north, as in the Blender kit.
The edge variants put their beam or expansion joint along the west side.
"""
from pathlib import Path
import runpy
import numpy as np

common = runpy.run_path(str(Path(__file__).resolve().parents[1]/'room_pbr.py'),
                        init_globals={'room':'bridges','seed':5150})
x,y,noise,ramp,write,studio_material,rng = (common[k] for k in
    ('x','y','noise','ramp','write','studio_material','rng'))

fine=noise(318)
grain=noise(137)
cloud=.58*noise(6)+.35*noise(15)+.19*noise(43)
pit=ramp(.68,1.36,grain+.3*fine)
wear=.12*cloud+.06*fine-.15*pit
fibre=noise(16,10.)*.62+noise(51,8.)*.3+.2*fine
px,py=x-.5,y-.5
OAK=np.array([112,66,40])
IRON=np.array([58,55,62])
BRASS=np.array([206,152,58])
BASALT=np.array([62,63,80])
STEEL=np.array([176,180,190])

def save(name,colour,height,ao,rough,metal):
    write(name,np.clip(colour/255,0,1),height,ao,rough,metal)

def rim(colour,height,ao,depth=.016):
    """A bevelled outer lip so adjacent slabs read as separate units."""
    d=.5-np.maximum(abs(px),abs(py))
    lip=ramp(0,depth,d)
    colour*=(.55+.45*lip)[...,None]
    height+=2.*lip
    ao*=.7+.3*lip
    return d

def studs(colour,height,metal,points,r=.011):
    for cx,cy in points:
        q=np.maximum(abs(x-cx),abs(y-cy))
        m=q<r
        colour[m]=(IRON*(1.1+.9*(r-q)/r)[...,None])[m]
        height[m]+=3.+120*(r-q[m])
        metal[m]=.85

# Five damp oak boards running east to west, nailed at both ends.
def boards(rows=5,offset=0.):
    row=np.floor(y*rows)
    fy=(y*rows)%1.
    key=(row*.37+offset)%1.
    seam=np.minimum(fy,1-fy)/rows
    lip=ramp(0,.008,seam)
    tone=.18*np.sin(key*41.)
    colour=OAK*(.78+.17*fibre+wear+tone)[...,None]*(.5+.5*lip)[...,None]
    height=2.2*lip+.6*fibre+.3*cloud-.3*pit
    ao=.62+.36*lip
    rough=.7+.08*fibre
    metal=x*0.
    nails=[(cx,(r+.5)/rows) for r in range(rows) for cx in (.045,.955)]
    return colour,height,ao,rough,metal,nails

colour,height,ao,rough,metal,nails=boards()
rim(colour,height,ao)
studs(colour,height,metal,nails)
save('planks',colour,height,ao,rough,metal)

colour,height,ao,rough,metal,nails=boards(offset=.21)
beam=x<.15
bedge=ramp(0,.012,.15-x)*ramp(0,.012,x)
colour[beam]=(OAK*.82*(.8+.2*noise(14,.12)[...,None]+wear[...,None]))[beam]*(.55+.45*bedge[beam])[...,None]
height[beam]=2.6+2.2*bedge[beam]+.5*noise(14,.12)[beam]
strap=beam&(abs(x-.075)<.042)
colour[strap]=(IRON*(.9+wear)[...,None])[strap]
height[strap]+=1.4
metal[strap]=.8
rough[strap]=.48
rim(colour,height,ao)
studs(colour,height,metal,[(.075,(k+.5)/5) for k in range(5)]+[(.955,(k+.5)/5) for k in range(5)],.014)
save('beam',colour,height,ao,rough,metal)

# Junction: a cross of boards, four radial braces and a brass pin.
colour,height,ao,rough,metal,nails=boards(offset=.47)
for brace in (abs(px)<.06,abs(py)<.06,abs(px-py)<.055,abs(px+py)<.055):
    edge=brace&~np.roll(brace,3,0)
    colour[brace]=(OAK*1.08*(.8+.18*fibre+wear)[...,None])[brace]
    height[brace]=4.+.6*fibre[brace]
cut=(abs(px)<.06)|(abs(py)<.06)|(abs(px-py)<.055)|(abs(px+py)<.055)
dist=np.minimum.reduce([abs(px)-.06,abs(py)-.06,abs(px-py)-.055,abs(px+py)-.055])
colour*=(1-.35*np.exp(-(dist/.006)**2))[...,None]
plate=np.maximum(abs(px),abs(py))<.075
colour[plate]=BRASS*.9
height[plate]=6.
metal[plate]=.92
rough[plate]=.35
pin=np.hypot(px,py)<.038
colour[pin]=(BRASS*(1.25-4*np.hypot(px,py))[...,None])[pin]
height[pin]=7.5-40*np.hypot(px[pin],py[pin])
rim(colour,height,ao)
studs(colour,height,metal,[(.5+s*.3,.5+t*.3) for s in (-1,1) for t in (-1,1)]+nails)
save('junction',colour,height,ao,rough,metal)

# Heat-crazed basalt voussoirs on a rotated, staggered bond.
def voussoirs(seed=0.):
    u=(px+py)*2.6+seed
    v=(py-px)*4.1
    row=np.floor(v)
    u=u+.5*(row%2)
    col=np.floor(u)
    fu,fv=u%1.,v%1.
    joint=np.minimum(np.minimum(fu,1-fu)/2.6,np.minimum(fv,1-fv)/4.1)+.004*cloud-.006*pit
    key=(col*.31+row*.73)%1.
    lip=ramp(0,.014,joint)
    craze=ramp(.022,.0,abs(noise(29)+.4*noise(61)))*lip
    colour=BASALT*(.5+.5*lip+wear+.2*np.sin(key*37.)*.5)[...,None]
    colour*=(1-.4*craze)[...,None]
    colour+=np.array([180,70,24])*(.25*ramp(.006,0,joint)*ramp(.3,.9,noise(9)))[...,None]
    height=3.*lip+.5*cloud+.25*fine-.6*pit-.8*craze
    ao=.55+.42*lip
    return colour,height,ao,.82+.06*grain,x*0.

colour,height,ao,rough,metal=voussoirs()
rim(colour,height,ao,.02)
save('voussoir',colour,height,ao,rough,metal)

colour,height,ao,rough,metal=voussoirs(.37)
joint=x<.12
rib=joint&((y*22)%1.<.55)
colour[joint]=(IRON*(.75+wear)[...,None])[joint]
height[joint]=1.5
colour[rib]=(IRON*1.25*(.9+wear)[...,None])[rib]
height[rib]=3.2
metal[joint]=.82
rough[joint]=.5
edgebar=joint&((abs(x-.012)<.012)|(abs(x-.108)<.012))
colour[edgebar]=IRON*1.4
height[edgebar]=4.
rim(colour,height,ao,.02)
studs(colour,height,metal,[(.06,(k+.5)/6) for k in range(6)],.012)
save('joint',colour,height,ao,rough,metal)

colour,height,ao,rough,metal=voussoirs(.71)
band=(abs(px)<.055)|(abs(py)<.055)
colour[band]=(IRON*(.9+wear)[...,None])[band]
height[band]=3.4
metal[band]=.8
rough[band]=.46
r=np.hypot(px,py)
a=np.arctan2(py,px)
star=r<(.06+.1*np.abs(((a/(2*np.pi)*8.)%1.)*2-1)**2.2)
facet=.75+.25*np.cos(a*8.+.4)+.2*np.sign(np.sin(a*8.))
colour[star]=(STEEL*facet[...,None])[star]
height[star]=6.5-20*r[star]
metal[star]=.95
rough[star]=.3
rim(colour,height,ao,.02)
studs(colour,height,metal,[(.5+s*k,.5) for s in (-1,1) for k in (.18,.36)]+[(.5,.5+s*k) for s in (-1,1) for k in (.18,.36)],.012)
save('keystone',colour,height,ao,rough,metal)

# Basalt, pale chips, black iron, oak, weathered oak, hemp, rusted straps,
# steel, brass, owner lacquer, forged iron, orange enamel, ember, lamp glass and soot.
palette=[(60,62,80),(84,86,104),(152,148,152),(44,42,50),
         (100,58,36),(136,88,54),(182,146,90),(104,70,56),
         (172,176,184),(206,152,58),(226,222,214),(72,70,78),
         (214,98,38),(255,168,64),(255,196,110),(30,28,34)]
slot=(4*x).astype(int)+4*(3-(4*y).astype(int))
metalmask=np.isin(slot,[3,7,8,9,11])
wood=np.isin(slot,[4,5])
rope=slot==6
twist=np.sin((x+y)*140.+3*noise(40))
tone=wear+np.where(wood,.22*fibre,np.where(rope,.16*twist,.06*grain))
height=np.where(rope,.9*twist,.74*cloud+.28*fine-.6*pit+.5*fibre*wood)
write('fittings',np.array(palette)[slot]/255*(1+tone)[...,None],height*(1-.6*metalmask),
      .95-.2*pit,np.where(np.isin(slot,[13,14]),.2,.8-.42*metalmask+.05*grain),.93*metalmask)
