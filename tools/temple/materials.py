"""Bookmatched malachite, fluted alabaster, submerged mosaic and shrine atlas."""
from pathlib import Path
import runpy
import numpy as np

common = runpy.run_path(str(Path(__file__).resolve().parents[1]/'room_pbr.py'),
                        init_globals={'room':'temple','seed':3210})
x,y,noise,ramp,write,studio_material,rng = (common[k] for k in
    ('x','y','noise','ramp','write','studio_material','rng'))

fine=noise(326)
cloud=.6*noise(6)+.38*noise(14)+.21*noise(51)
pit=ramp(.63,1.34,noise(159)+.3*fine)
wear=.116*cloud+.053*fine-.135*pit
vein=ramp(.071,.003,abs(noise(7)+.18*noise(25)+.082*noise(70)))
# Uneven bands follow the mineral growth contours within each cut.
u,v=x*3,y*3
s,t=u%1,v%1
jitter=rng.random((3,3,3))[(u.astype(int),v.astype(int))]
field=.21*cloud+.03*noise(29)+.12*noise(4)+.73*(s+np.where(jitter[:,:,0]<.5,t,1-t))+jitter[:,:,1]
phase=field*15.
bands=.096*np.sin(phase)+.043*np.cos(phase*2.9)+.025*np.sin(phase*6.7)
ore=ramp(.949,1.,np.cos(phase*1.71))*.22
cut=np.minimum(.5-abs(s-.5),.5-abs(t-.5))+.003*cloud-.014*pit
lip=ramp(0,.036,cut)
edge=np.exp(-((cut-.034)/.024)**2)
level=(.81+wear+.34*jitter[:,:,2]+bands+ore)*(.21+.79*lip)
colour=np.array((27,98,78))*level[...,None]+(ore+.37*edge)[...,None]*[99,86,34]
h=4.1*lip+.42*cloud+.13*fine-.6*pit+.42*bands
ao=.39+.58*lip
rough=.396+.07*cloud+.054*fine+.16*pit
metal=0*x
write('malachite',colour/255,h,ao,rough,metal)
# A border can be sampled independently on each edge of a connected pool.
a,b=abs(x-.5),abs(y-.5)
d=.5-np.maximum(a,b)
along=np.minimum(a,b)
def add(mask,rgb,level,height,r,m):
    colour[mask]=(level[...,None]*rgb)[mask]
    h[mask]=np.broadcast_to(height,x.shape)[mask]
    ao[mask]=.962
    rough[mask]=np.broadcast_to(r,x.shape)[mask]
    metal[mask]=m

def gold(dist,width):
    bevel=ramp(width,width*.51,dist)
    add(dist<width*1.21,[209,144,66],(.22+bevel*.85)*(1+wear),4+2.5*bevel+.2*fine,.38+.05*fine,.91)

flute=.5+.5*np.cos(32*np.pi*along)
ridge=ramp(.018,.035,d)*ramp(.152,.13,d)
add(d<.161,[192,165,138],(.54+.34*ridge+.2*flute+wear+.13*vein),
    3.6+1.6*ridge+flute+.2*fine,.53+.05*fine,.03)
gold(np.minimum(abs(d-.014),abs(d-.149)),.013)
badge=np.maximum(along,abs(d-.081))+.41*np.minimum(along,abs(d-.081))
gold(badge,.082)
add(badge<.067,[31,66,57],.88+wear,5+.2*fine,.39,.24)
gold(abs(d-.081)+along*1.54,.045)
write('marble',colour/255,h,ao,rough,metal)
# The water shader adds moving light on the submerged mosaic.
depth=.65+.24*noise(5)+.15*noise(11)+.07*noise(32)
bed=np.clip(depth*.31+.6+wear+.1*bands,.37,1.32)*(.57+.43*lip)
write('pool',bed[...,None]*[.036,.306,.265],.68*cloud+.39*lip+.064*fine,.77+.21*lip,.218+.019*fine,metal*0)
palette=[(43,40,47),(71,66,67),(193,159,128),(238,211,167),
         (20,77,62),(37,117,89),(139,23,35),(69,40,28),
         (124,74,38),(212,141,60),(205,44,38),(247,193,98),
         (13,97,89),(61,188,170),(255,137,40),(37,28,28)]
slot=(4*x).astype(int)+4*(3-(4*y).astype(int))
metal=np.isin(slot,[8,9,11])
gem=np.isin(slot,[4,5,12,13])
lustre=noise(215,.14)*.071
colour=np.array(palette)[slot]/255*(1.+wear+.117*vein+lustre*metal+gem*bands)[...,None]
write('sanctuary',colour,.49*cloud+.19*fine-.38*pit+.26*vein+lustre*metal,
      .97-.13*pit,.686-.37*metal-.427*gem+.057*fine,.948*metal+.06*gem)
