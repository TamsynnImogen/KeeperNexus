"""Packed earth and straw, oak, iron, eggshell and slate for the Hatchery."""
from pathlib import Path
import runpy
import numpy as np

common=runpy.run_path(str(Path(__file__).resolve().parents[1]/'room_pbr.py'),
                      init_globals={'room':'hatchery','seed':73821})
x,y,noise,ramp,write,studio_material,rng=(common[k] for k in
    ('x','y','noise','ramp','write','studio_material','rng'))
# Warped clay polygons. Use a wrapping lattice and keep straw inside the slab.
n=9
u,v=n*x+.078*noise(17)+.021*noise(99),n*y+.081*noise(18)+.02*noise(89)
points=rng.uniform(.12,.88,(n,n,2))
first,second=np.full_like(x,9.),np.full_like(x,9.)
for a in (-1,0,1):
    for b in (-1,0,1):
        i,j=np.floor(u).astype(int)+a,np.floor(v).astype(int)+b
        p=points[i%n,j%n]
        dist=np.hypot(u-i-p[:,:,0],v-j-p[:,:,1])
        second=np.minimum(second,np.maximum(first,dist))
        first=np.minimum(first,dist)
dirt=noise(8)*.52+noise(26)*.38+noise(83)*.22
grit=noise(247)*.51+noise(430)*.36
crack=(1-ramp(.008,.13,second-first))*ramp(-.7,.62,dirt+grit*.3)
rim=ramp(.32,.49,np.maximum(abs(x-.5),abs(y-.5)))
colour=np.array([.48,.295,.157])*(1+.17*dirt+.135*grit-.37*crack-.14*rim)[:,:,None]
height=dirt*1.8+grit*.33-crack*1.7-first*1.1
ao=.975-.27*crack-.06*rim
rough=.827+grit*.056
for _ in range(47):
    cx,cy=rng.uniform(35,477,2)
    for _ in range(rng.integers(3,12)):
        i,j=np.clip(rng.normal([cx,cy],19),23,488).astype(int)
        patch=np.s_[j-22:j+23,i-22:i+23]
        dx,dy=x[patch]*512-i,y[patch]*512-j
        a=rng.uniform(0,np.pi)
        length=rng.uniform(6,19)
        t=(dx*np.cos(a)+dy*np.sin(a))/length
        s=dy*np.cos(a)-dx*np.sin(a)+rng.uniform(-2,2)*t*t
        mask=(1-ramp(.75,1,abs(t)))*(1-ramp(.56,1.65,abs(s)))
        colour[patch]*=1-mask[:,:,None]
        colour[patch]+=mask[:,:,None]*rng.uniform(.64,1.09)*[.97,.664,.245]
        height[patch]+=mask*.89
        ao[patch]=ao[patch]*(1-mask)+.99*mask
        rough[patch]-=.08*mask
write('litter',colour,height,ao,rough,x*0)

paints=[(96,51,29),(148,76,37),(182,109,53),(61,35,26),
        (66,62,67),(96,91,87),(59,58,72),(83,78,88),
        (71,63,59),(208,139,59),(197,29,26),(222,165,67),
        (249,219,174),(167,94,32),(255,177,56),(29,22,20)]
slot=(x*4).astype(int)+4*(3-(y*4).astype(int))
iron=np.isin(slot,[8,9])
wood=(slot<4)|(slot==13)
cloud=.57*noise(17)+.37*noise(43)
grain=noise(213,.083)*.61+.33*np.sin(771*y+cloud*7+noise(26))
pits=ramp(.81,1.51,grit+cloud*.32)
tone=cloud*.16+grit*.075+np.where(wood,.23*grain,-.19*pits)
colour=np.array(paints)[slot]/255*(1+tone[:,:,None])
height=.7*cloud+.26*grit+np.where(wood,.59*grain,-.48*pits)
rough=np.where(iron,.36,np.where(wood,.67,.78))+.068*cloud+.051*grit
write('timber',colour,height*np.where(iron|(slot==12),.38,1),.99-.21*pits,rough,iron*.89)
