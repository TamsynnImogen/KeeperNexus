"""Polished rhombi, a silver thread border, the moon-phase disc and the spirit atlas."""
from pathlib import Path
import runpy
import numpy as np

common = runpy.run_path(str(Path(__file__).resolve().parents[1]/'room_pbr.py'),
                        init_globals={'room':'spirit','seed':2321})
x,y,noise,ramp,write = (common[k] for k in ('x','y','noise','ramp','write'))

fine=noise(331)
grain=noise(141)
cloud=.57*noise(6)+.34*noise(16)+.18*noise(44)
pit=ramp(.69,1.37,grain+.3*fine)
wear=.08*cloud+.04*fine-.08*pit
DARK=np.array([24,28,46])
LIGHT=np.array([50,60,92])
SILVER=np.array([206,212,226])
GLOW=np.array([226,240,255])

def save(name,colour,height,ao,rough,metal=None):
    write(name,np.clip(colour/255,0,1),height,ao,rough,x*0. if metal is None else metal)

def rhombi():
    """Blue-black polished stone set as diagonal rhombi, two tones, veined."""
    u,v=(x+y)*3.,(x-y)*3.
    cu,cv=np.floor(u),np.floor(v)
    fu,fv=u-cu,v-cv
    joint=np.minimum(np.minimum(fu,1-fu),np.minimum(fv,1-fv))
    tone=((cu+cv)%2)
    vein=ramp(.985,1.,np.abs(np.sin(5*noise(4)+14*x+6*y+4*noise(22))))*ramp(.3,.9,noise(7))
    base=np.where((tone>0)[...,None],LIGHT,DARK)*(1+wear+.08*noise(30)+.2*vein*(tone*.6+.4))[...,None]
    lip=ramp(0,.02,joint)
    colour=np.where((joint<.006)[...,None],np.array([14,16,24]),base*(.82+.18*lip)[...,None])
    height=1.6*lip+.2*cloud+.1*fine
    return colour,height,.6+.38*lip,.28+.1*grain+.2*(1-lip)

colour,height,ao,rough=rhombi()
save('rhombi',colour,height,ao,rough)

# Border. Image rows near y=0 face the room boundary: a slate band out to
# y=.17 inlaid with a fine silver thread, and a crescent moon at x=.5.
colour,height,ao,rough=rhombi()
metal=x*0.
band=y<.17
slate=np.array([52,58,78])*(1+wear+.05*noise(60))[...,None]
colour=np.where(band[...,None],slate,colour)
height=np.where(band,.3*cloud+.15*fine+.4,height)
rough=np.where(band,.55+.08*grain,rough)
ao=np.where(band,.9,ao*(1-.35*np.exp(-((y-.17)/.01)**2)))
thread=(np.abs(y-.11)<.007)|(np.abs(y-.135)<.0035)
r=np.hypot(x-.5,(y-.06)*1.)
moon=(r<.035)&(np.hypot(x-.515,y-.065)>.03)
for m in (thread,moon):
    colour[m]=SILVER
    height[m]+=1.2
    metal[m]=.95
    rough[m]=.25
save('border',colour,height,ao,rough,metal)

# Moon-phase disc: a silver ring of eight phases round a pale cold light.
colour,height,ao,rough=rhombi()
metal=x*0.
px,py=x-.5,y-.5
r=np.hypot(px,py)
a=np.arctan2(py,px)
silver=(np.abs(r-.33)<.006)|(np.abs(r-.15)<.005)|((np.abs(px)<.004)|(np.abs(py)<.004))&(r>.15)&(r<.33)
for k in range(8):
    t=k*np.pi/4
    mx,my=.33*np.cos(t),.33*np.sin(t)
    d=np.hypot(px-mx,py-my)
    phase=np.cos(t)  # waxing to waning: the dark disc slides across
    dark=np.hypot(px-mx-.075*phase,py-my)<.05
    disc=(d<.05)
    colour[disc]=SILVER*.95
    colour[disc&dark&(k!=0)]=np.array([40,46,66])
    height[disc]+=1.0
    metal[disc&~dark]=.95
    rough[disc]=.25
for t in (np.pi/2,-np.pi/2,0,np.pi):
    d=np.abs(px-.42*np.cos(t))/.025+np.abs(py-.42*np.sin(t))/.045
    gem=d<1
    colour[gem]=SILVER
    metal[gem]=.95
colour[silver]=SILVER
metal[silver]=.95
rough[silver]=.25
height[silver]+=1.
light=np.exp(-(r/.09)**2)
colour=colour*(1-light[...,None])+GLOW*light[...,None]
rough=np.where(r<.14,.15,rough)
save('moon',colour,height,ao,rough,metal)

# Dusk stone, dusk stone alternate, pale silver stone, polished silver, dark
# silver, frosted glass, spectral wisp, pearl shroud, blue crystal, gold,
# owner colour, candle wax, flame, slate, recess shadow and cold light.
palette=[(38,44,68),(52,60,90),(150,156,176),(214,218,230),
         (120,126,142),(160,190,220),(226,240,255),(222,222,232),
         (70,120,190),(222,176,70),(226,222,214),(236,226,196),
         (255,200,110),(46,52,70),(14,16,24),(196,226,255)]
slot=(4*x).astype(int)+4*(3-(4*y).astype(int))
metal=np.isin(slot,[3,4,9])
glass=np.isin(slot,[5,6,8,15])
cloth=np.isin(slot,[7])
weave=noise(256,1.)*.5+noise(256,1.)*.5
tone=wear+np.where(cloth,.08*weave,np.where(glass,.05*cloud,.07*grain))
height=np.where(cloth,.16*weave+.12*cloud,np.where(glass,.1*cloud,.6*cloud+.25*fine-.5*pit))
rough=np.where(cloth,.85,np.where(glass,.1,np.where(metal,.25,.6+.05*grain)))
write('spiritkit',np.array(palette)[slot]/255*(1+tone)[...,None],height*(1-.6*metal),
      .95-.2*pit,rough,.95*metal)
