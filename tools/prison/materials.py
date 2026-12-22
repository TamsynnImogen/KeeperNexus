"""Damp slate, battered iron and straw for the Keeper's lockup."""
from pathlib import Path
import runpy
import numpy as np

common = runpy.run_path(str(Path(__file__).resolve().parents[1]/'room_pbr.py'),
                        init_globals={'room':'prison','seed':64117})
x,y,noise,ramp,write,studio_material,rng = (common[k] for k in
    ('x','y','noise','ramp','write','studio_material','rng'))

def tint(rgb, level):
    return np.array(rgb)/255 * level[...,None]

fine=noise(390)
cloud=noise(5)*.56+noise(16)*.34+noise(52)*.22+noise(107)*.12
chips=ramp(.34,1.38,noise(69)+.51*noise(138)+.12*fine)
scuff=.13*cloud+.08*fine-.17*chips
# Five hand-fitted flagstones. The joints on the two sides are staggered.
left=x<.512
dx=np.minimum(np.minimum(x,1-x),abs(x-.512))
dy=np.minimum(np.minimum(y,1-y),np.where(left,np.minimum(abs(y-.283),abs(y-.761)),abs(y-.553)))
d=np.minimum(np.minimum(dx,dy),.69*(dx+dy-.024))-.014*chips+.0028*fine+.004*cloud
edge=ramp(.001,.019,d)
worn=np.exp(-np.square((d-.014)/.008))
vein=np.exp(-np.square((noise(7)+.072*cloud+.02*fine)/.036))
tone=np.where(left,np.where(y<.283,.82,np.where(y<.761,1.07,.93)),np.where(y<.553,.94,1.13))
wet=ramp(-.18,.71,cloud+.29*noise(12))
stone=tint((89,89,98),tone*(.978+scuff-.21*wet+.42*worn+.19*vein+.085*noise(12))*(.26+.74*edge))
height=5.8*edge+1.12*cloud-.68*chips+.16*fine+tone
ao=.35+.63*edge
rough=.74-.31*wet+.09*chips+.06*fine
# Loose stems collect in seams rather than covering the paving.
straw=np.zeros_like(x)
for a,b in ((.522,.267),(.837,.56),(.32,.757),(.926,.083)):
    for _ in range(18):
        theta=rng.uniform(-1.22,1.22)
        u=x-a+rng.normal(0,.026)
        v=y-b+rng.normal(0,.012)
        length=u*np.cos(theta)+v*np.sin(theta)
        cross=v*np.cos(theta)-u*np.sin(theta)+length*length*rng.normal(0,2.)
        stem=ramp(.0037,.0009,abs(cross))*ramp(rng.uniform(.041,.105),.011,abs(length))
        straw=np.maximum(straw,stem*rng.uniform(.59,1.))
base=stone+(tint((211,151,66),1+.119*fine)-stone)*straw[...,None]
write('slate',base,height+.91*straw,ao+.35*straw,rough,np.zeros_like(x))

# Square drain cover, crossbars, rivets and inset ring seat.
u,v=abs(x-.5),abs(y-.5)
r=np.maximum(u,v)
inner=r<.227
frame=(r>=.227)&(r<.307)
gap=np.minimum(abs(r-.227),abs(r-.307))
bars=np.minimum(abs((u*8+.5)%1-.5),abs((v*8+.5)%1-.5))
grid=ramp(.186,.106,bars)
bolt=np.hypot(((np.minimum(u,v)+.054)% .108)-.054,r-.268)
stud=ramp(.019,.012,bolt)
iron=tint((108,80,65),1+scuff+.42*stud)
diag=ramp(.002,.01,abs(u-v))
rim=np.where(r<.319,ramp(.307,.319,r),1)*diag
grate=stone*(.31+.69*rim[...,None])
grate[inner]=(iron*(.104+.89*grid[...,None]))[inner]
grate[frame]=(iron*(.36+.67*ramp(.0,.009,gap))[...,None])[frame]
write('grate',grate,np.where(frame,4.1+1.7*stud,np.where(inner,2.87*grid,3.13*rim))+.28*fine,
      np.where(inner,.3+.69*grid,.71+.24*rim+.21*frame),np.where(r<.307,.36,rough),.86*(r<.307))

# Recessed perimeter gutter. V increases towards the middle of the room.
depth=1-y
band=np.minimum(depth,1-depth)
rail=band<.244
pin=np.hypot(((x*7)%1-.5)*.74,band-.117)
riv=ramp(.078,.045,pin)
picket=ramp(.138,.073,abs((x*14)%1-.5))
lip=ramp(.025,.085,np.minimum(band,abs(band-.244)))
iron=tint((108,79,64),1+scuff+.86*riv)
write('drain',iron*np.where(rail,.59+.41*lip,.111+.78*picket)[...,None],
      np.where(rail,2.88+1.71*lip+1.74*riv,2.81*picket)+.21*fine,
      np.where(rail,.96,.27+.61*picket),.41+.071*fine,.86*np.where(rail,1,picket))

palette=[(52,51,61),(75,75,85),(100,96,99),(18,14,17),
         (58,46,43),(106,74,52),(137,79,39),(85,47,30),
         (95,77,71),(191,125,50),(190,31,22),(161,141,122),
         (187,121,47),(235,182,87),(255,164,47),(50,99,110)]
slot=(4*x).astype(int)+4*(3-(4*y).astype(int))
metal=np.isin(slot,[4,5,8,9,11])
wood=np.isin(slot,[6,7])
hay=np.isin(slot,[12,13])
grain=noise(311,.046)
rust=ramp(.33,1.25,noise(35)+.51*cloud+.19*fine)*np.isin(slot,[4,5,8])
tone=1+scuff+.045*fine+grain*(.26*wood+.27*hay)+.081*vein
colour=np.array(palette)[slot]/255*tone[...,None]+tint((61,14,-8),rust)
write('ironwork',colour,.71*cloud+.24*fine-.83*chips+.58*grain*(hay|wood)+.34*rust,
      .969-.196*chips,.68-.35*metal+.29*rust+.059*fine-.49*(slot==15),.89*metal-.71*rust)
