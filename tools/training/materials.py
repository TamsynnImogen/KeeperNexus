"""Chopped oak sleepers, worn chalk and studded iron for the training yard."""
from pathlib import Path
import runpy
import numpy as np

common = runpy.run_path(str(Path(__file__).resolve().parents[1]/'room_pbr.py'),
                        init_globals={'room':'training','seed':51961})
x,y,noise,ramp,write,studio_material,rng = (common[k] for k in
    ('x','y','noise','ramp','write','studio_material','rng'))

def tint(rgb, level):
    return np.array(rgb)/255 * level[...,None]

fine = noise(355)
grain = noise(145,.07)
cloud = .61*noise(9)+.35*noise(34)+.19*noise(87)
pit = ramp(.62,1.54,noise(154)+.27*fine)
u,v = (4*x)%1,(4*y)%1
tile = (4*x).astype(int)+4*(4*y).astype(int)
a = u-rng.uniform(-.22,1.12,16)[tile]
b = v-rng.uniform(-.22,1.12,16)[tile]
r = np.hypot(a,b)+.034*cloud+.012*np.sin(8*a+5*b)
rings = np.sin(82*r+1.65*np.cos(8*r)+.77*fine)
split = np.exp(-np.square((np.sin(np.arctan2(a,b)*3.0+.086*cloud)+.024*fine)*38))*ramp(.28,.62,r)
endgrain = .123*rings-.18*ramp(.61,1,rings)-.43*split
du,dv = np.minimum(u,1-u),np.minimum(v,1-v)
d = np.minimum(np.minimum(du,dv),.67*(du+dv-.051))-.024*pit+.006*fine+.009*cloud
bevel = ramp(.0,.055,d)
worn = np.exp(-np.square((d-.036)/.021))
gouge = np.zeros_like(x)
for _ in range(65):
    dx,dy = x-rng.random(),y-rng.random()
    angle = rng.uniform(0,np.pi)
    cut = dx*np.cos(angle)+dy*np.sin(angle)
    span = dx*np.sin(angle)-dy*np.cos(angle)
    gouge += np.exp(-(cut/.0018)**2-(span/.027)**2)
wear = .135*cloud+.079*fine-.114*pit+.16*gouge
base = tint((133,79,47),(.97+wear+endgrain+.32*worn)*rng.uniform(.81,1.08,16)[tile]*(.32+.68*bevel))
height = 3.36*bevel+.89*cloud+.16*fine+1.43*endgrain-.74*pit-.82*gouge
ao = .39+.58*bevel-.16*split
rough = .57+.079*fine+.087*cloud+.13*pit-.12*worn
write('blocks',base,height,ao,rough,np.zeros_like(x))

# Uneven double chalk circle and four alignment marks rubbed into the grain.
cx,cy = x-.5,y-.5
radius = np.hypot(cx,cy)+.0031*cloud+.0016*fine
paint = (abs(radius-.404)<.013)|(abs(radius-.373)<.003)
paint |= (np.minimum(abs(cx),abs(cy))<.008)&(radius>.269)&(radius<.449)
pigment = paint*bevel*ramp(-1.23,.05,cloud+.48*fine-.61*pit)
white = tint((227,202,158),1+.068*fine)
write('circle',base+(white-base)*pigment[...,None],height+.47*pigment,ao,rough+.26*pigment,np.zeros_like(x))

# A single strip for all sides of the room, with the outer stone at y=1.
depth = 1-y
dist = np.hypot(((5*x)%1-.5)*1.41,depth-.817)
iron = depth>.66
rivet = dist<.094
stone = depth<.403
seam = np.minimum((x*3)%1,1-(x*3)%1)
lip = np.minimum.reduce([depth,1-depth,abs(depth-.403),abs(depth-.66)])
cut = np.where(stone,np.minimum(seam,lip),lip)
roll = ramp(.005,.055,cut-.017*pit)
colour = tint((167,42,28),1+wear)
colour[stone] = tint((81,77,80),1+wear)[stone]
colour[iron] = tint((82,71,65),1+wear)[iron]
colour[rivet] = tint((194,142,81),1+wear)[rivet]
colour *= (.48+.52*roll)[...,None]
write('rail',colour,3.4*roll+2.1*ramp(.098,.0,dist)+.36*fine+.72*cloud,
      .5+.48*roll,.61-.249*iron+.053*fine,.91*iron)

# Slate, weathered hides, iron, oak, brass, owner lacquer and cut straw.
palette = [(61,56,62),(88,80,82),(108,95,90),(34,25,26),
           (93,46,29),(142,77,41),(154,93,51),(101,57,31),
           (65,58,55),(197,128,49),(178,37,29),(177,163,139),
           (203,141,62),(236,185,97),(255,163,44),(109,30,22)]
slot = (x*4).astype(int)+4*(3-(y*4).astype(int))
metal = np.isin(slot,[8,9,11])
hide = np.isin(slot,[4,5])
wood = np.isin(slot,[6,7,10,15])
straw = np.isin(slot,[12,13])
fibres = noise(302,.051)
creases = np.exp(-np.square((noise(19)+.24*cloud+.042*fine)/.114))
tone = wear+np.where(wood,.23*grain,np.where(straw,.31*fibres,np.where(hide,-.226*creases,.064*gouge)))
height = .79*cloud+.19*fine-.47*pit+.59*grain*wood-.43*creases*hide+.82*straw*fibres
write('gear',np.array(palette)[slot]/255*(1+tone[...,None]),height*(1-.64*metal),
      .975-.22*pit-.12*creases*hide,.59-.25*metal+.19*straw+.081*cloud+.039*fine,.91*metal)
