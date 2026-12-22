"""Oiled walnut, quilted wool, aged stone and woven curtains for the Lair."""
from pathlib import Path
import runpy
import numpy as np

common=runpy.run_path(str(Path(__file__).resolve().parents[1]/'room_pbr.py'),
                      init_globals={'room':'lair','seed':17194})
x,y,noise,ramp,write,studio_material,rng=(common[k] for k in
    ('x','y','noise','ramp','write','studio_material','rng'))

row=(6*y).astype(int)
join=np.array([.36,.61,.43,.72,.31,.58])[row]
wear=noise(76)*.0016+noise(281)*.0009
edge=np.minimum(np.minimum(abs(x-join),np.minimum(x,1-x)),np.minimum(y*6%1,1-y*6%1)/6)+wear
bevel=ramp(.002,.014,edge)
gap=ramp(.0001,.0052,edge)
cloud=.63*noise(12)+.28*noise(42)
grain=noise(185,.052)
fine=noise(340)
knots=np.hypot((x-np.array([.77,.24,.33,.51,.57,.87])[row])*2.8,(y*6%1-.51))
lines=np.sin(y*380+6*cloud+1.5*grain+4*np.exp(-knots*knots*9))
tone=np.where(x<join,.09,-.08)*(-1.)**row+.143*grain+.094*cloud+.061*lines+.05*fine
wood=np.array([.475,.259,.167])*((1+tone)*(.4+.6*gap)*(.81+.19*bevel))[:,:,None]
height=1.72*bevel+.38*grain+.25*lines+.084*fine
ao=.49+.5*bevel
rough=.49+.067*cloud+.065*grain+.29*(1-bevel)
metal=np.zeros_like(x)
write('walnut',wood,height,ao,rough,metal)

# A quilted field, twisted border threads and inward facing crescents.
u,v=x-.5,y-.5
r=np.hypot(u,v)
a=np.arctan2(v,u)
t=(a+np.pi/10)%(np.pi/5)-np.pi/10
dx,dy=r*np.cos(t)-.308,r*np.sin(t)
moon=(np.hypot(dx,dy)<.042)&(np.hypot(dx+.014,dy+.011)>.035)
braid=(abs(r-.402)<.006)|(abs(r-.371)<.003)|(abs(r-.386+.004*np.sin(88*a))<.004)
gold=(moon|braid).astype(float)
stitch=np.minimum(abs(np.sin((u+v)*41)),abs(np.sin((u-v)*41)))
tuft=ramp(.01,.97,stitch)
field=np.array([.44,.087,.193])*((.77+.22*tuft+.114*fine+.084*cloud)*(1-.11*np.sin(r*58)))[:,:,None]
cloth=field*(1-gold[:,:,None])+np.array([.927,.612,.269])*(gold*(1+.116*fine))[:,:,None]
rug=1-ramp(.424,.432,r)
fringe=1-ramp(.43,.482,r)
write('moonrug',wood*(1-rug[:,:,None])*(1-.38*(fringe-rug))[:,:,None]+cloth*rug[:,:,None],
      height*(1-rug)+(3.5+.8*tuft+.46*gold+.21*fine)*rug,ao*(1-fringe)+.91*fringe,
      rough*(1-rug)+(.88-.41*gold)*rug,.35*gold)

paints=[(65,57,68),(80,71,78),(97,86,90),(41,32,45),
        (75,24,43),(111,34,58),(143,50,75),(104,60,37),
        (96,58,31),(202,137,63),(220,39,36),(240,187,102),
        (68,45,41),(234,206,160),(255,151,38),(32,21,29)]
slot=(x*4).astype(int)+4*(3-(y*4).astype(int))
metal=np.isin(slot,[8,9,11])
silk=np.isin(slot,[4,5,6])
speck=ramp(.71,1.44,fine+.36*cloud)
vein=np.exp(-np.square((noise(19)+.5*cloud+.05*fine)/.087))
weave=np.sin(661*x)*np.sin(684*y)
tone=cloud*.149+fine*.066-.131*speck+np.where(silk,.131*weave,np.where(slot==7,.16*grain,.084*vein))
colour=np.array(paints)[slot]/255*(1+tone[:,:,None])
height=np.where(silk,.116*weave,.72*cloud+.31*vein-.39*speck)+.17*fine
rough=np.where(metal,.34,np.where(silk,.78,.655))+.085*cloud+.056*fine
write('alcove',colour,np.where(metal,.38*height,height),.98-.21*speck,rough,.92*metal)
