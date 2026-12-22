"""Kiln-fired paving, polished brass, verdigris and scorched oak."""
from pathlib import Path
import runpy
import numpy as np

common = runpy.run_path(str(Path(__file__).resolve().parents[1]/'room_pbr.py'),
                        init_globals={'room':'torture','seed':7271})
x,y,noise,ramp,write,studio_material,rng = (common[k] for k in
    ('x','y','noise','ramp','write','studio_material','rng'))

def tint(rgb, level):
    return np.array(rgb)/255*level[...,None]

cloud=.54*noise(6)+.42*noise(21)+.25*noise(74)
fine=noise(358)
pit=ramp(.53,1.23,noise(103)+.32*fine)
wear=.161*cloud+.103*fine-.17*pit
row=(y*10).astype(int)
u=x*5+.5*(row%2)
v=y*10
idx=row*6+u.astype(int)
dx=np.minimum(u%1,1-u%1)*2
dy=np.minimum(v%1,1-v%1)
dist=np.minimum(np.minimum(dx,dy),.701*(dx+dy-.096))-.061*pit+.013*cloud+.007*fine
roll=ramp(.0,.099,dist)
lip=np.exp(-((dist-.082)/.048)**2)
bake=rng.uniform(.7,1.14,60)[idx]
clay=tint((132,61,47),bake*(1.+wear+.26*lip)*(.278+.722*roll))
char=ramp(.75,.96,1.55-bake+.12*cloud)
clay+=tint((-33,3,15),char*roll)
relief=3.76*roll+.57*cloud-.43*pit+.169*fine+.75*bake
ao=.42+.54*roll
rough=.72+.084*cloud+.069*fine-.157*lip
write('clinker',clay,relief,ao,rough,np.zeros_like(x))

# A fixed bronze rim surrounds the moving circular tile.
a,b=x-.5,y-.5
r=np.hypot(a,b)
theta=np.arctan2(a,b)
stud=np.hypot(r-.339,np.sin(8*theta)*.041)
rivet=ramp(.014,.008,stud)
edge=np.minimum(abs(r-.304),abs(r-.375))
ridge=ramp(.0,.012,edge)
inside=r<.383
bronze=tint((148,93,49),(.39+.61*ridge)*(1.+wear+.42*rivet))
colour=np.where(inside[...,None],bronze,clay)
write('roundel',colour,np.where(inside,4.23*ridge+2.49*rivet+.26*fine,relief),
      np.where(inside,.51+.46*ridge,ao),np.where(inside,.39+.068*fine,rough),inside*.86)

# Repeating diagonal mesh with a band of dressed basalt along the outer edge.
depth=1-y
bars=np.minimum(abs((10*x+.88*depth)%1-.5),abs((10*x-.88*depth)%1-.5))
mesh=ramp(.134,.051,bars)
stone=depth<.357
rim=(depth<.491)|(depth>.879)
seam=np.minimum((5*x)%1,1-(5*x)%1)
lip=np.minimum.reduce((abs(depth-.357),abs(depth-.491),abs(depth-.879),depth,1-depth))
bevel=ramp(.01,.067,np.where(stone,np.minimum(lip,seam),lip)-.023*pit)
lattice=tint((145,91,49),np.where(rim,.49+.51*bevel,.099+.85*mesh)*(1.+wear))
lattice[stone]=tint((77,73,82),(.49+.51*bevel)*(1+wear))[stone]
badge=(abs(x-.5)<.057)&(depth>.402)
lattice[badge]=tint((110,72,42),.97+wear)[badge]
write('lattice',lattice,np.where(rim,3.04*bevel,2.58*mesh)+1.83*badge+.17*fine,
      np.where(rim,.95,.22+.685*mesh),np.where(stone,.69,.39)+.045*fine,.86*(~stone))

palette=[(53,49,56),(81,76,78),(110,99,92),(31,21,21),
         (102,42,34),(136,53,39),(144,82,41),(96,50,30),
         (82,66,54),(202,136,63),(188,35,29),(152,134,114),
         (116,87,52),(116,25,24),(255,161,43),(66,44,34)]
slot=(4*x).astype(int)+4*(3-(4*y).astype(int))
metal=np.isin(slot,[8,9,11,12,15])
wood=np.isin(slot,[6,7])
grain=noise(271,.063)
patina=ramp(-.04,.64,noise(18)+.27*fine+.29*cloud)*(slot==12)
tone=1+wear+wood*.25*grain+.059*noise(131)
colour=np.array(palette)[slot]/255*tone[...,None]+tint((-54,14,26),patina)
write('fittings',colour,.76*cloud+.22*fine-.73*pit+.56*grain*wood+.14*patina,
      .957-.17*pit,.674-.35*metal+.23*patina+.062*fine,.91*metal-.61*patina)
