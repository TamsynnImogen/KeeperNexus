"""Heat-scaled iron, firebrick, walnut, blued steel and hammered copper."""
from pathlib import Path
import runpy
import numpy as np

common = runpy.run_path(str(Path(__file__).resolve().parents[1]/'room_pbr.py'),
                        init_globals={'room':'workshop','seed':13821})
x,y,noise,ramp,write,studio_material,rng = (common[k] for k in
    ('x','y','noise','ramp','write','studio_material','rng'))

def tint(rgb, light):
    return np.array(rgb)/255*light[...,None]

fine=noise(330)
cloud=.62*noise(5)+.41*noise(18)+.22*noise(63)
ash=noise(117)+.36*fine
pit=ramp(.58,1.19,ash)
wear=.14*cloud+.072*fine-.165*pit
# Nine flagstones, bevelled and chipped along the seams.
a,b=abs(x-.5),abs(y-.5)
u,v=(x-.04)/.92*3,(y-.04)/.92*3
i,j=np.clip(u.astype(int),0,2),np.clip(v.astype(int),0,2)
dx,dy=abs(u%1-.5),abs(v%1-.5)
d=np.minimum(.5-np.maximum(dx,dy),(.929-dx-dy)*.71)-pit*.034+.008*cloud
lip=ramp(.003,.045,d)
slate=tint((89,77,78),(.31+.69*lip)*(1.+wear+.32*np.exp(-((d-.041)/.016)**2))*rng.uniform(.87,1.11,9)[i+3*j])
slate+=tint((26,4,-7),ramp(.47,1.37,noise(9))*.57)
h=3.5*lip+.78*cloud+.18*fine-.36*pit
ao=.43+.52*lip
rough=.7+.085*cloud-.13*pit
metal=np.zeros_like(x)

def overlay(mask,colour,rise,shine,occlusion=.94,conduct=.88):
    slate[mask]=colour[mask]
    for dst,value in ((h,rise),(ao,occlusion),(rough,shine),(metal,conduct)):
        dst[mask]=np.broadcast_to(value,x.shape)[mask]

def iron(mask,dist,stud):
    bevel=ramp(.001,.009,dist)
    rivet=ramp(.014,.004,stud)
    steel=tint((106,84,74),(.42+.58*bevel)*(1.+wear))+tint((115,78,34),rivet)
    overlay(mask,steel,3.68*bevel+.31*ash+2.4*rivet,.47+.06*ash-.17*rivet,.5+.45*bevel)

edge=.5-np.maximum(a,b)
iron(edge<.04,np.minimum(edge,.04-edge),np.hypot(np.maximum(a,b)-.479,abs(np.minimum(a,b)-.24)-.235))
write('flags',slate,h,ao,rough,metal)

# Central vent with a chamfered surround and 36 glowing apertures.
# A 45 degree cut at each corner. Keep the corner bores inside the
# inner edge of the frame, including the bevel at the outer lip.
radius=np.maximum(np.maximum(a,b),(a+b-.108)/np.sqrt(2))
band=np.minimum(abs(radius-.285),abs(radius-.326))
iron(radius<.326,band,np.hypot(a-.25,b-.25))
hole=np.hypot((a/.083)%1-.5,(b/.083)%1-.5)
openings=(np.maximum(a,b)<.249)&(hole<.372)
assert radius[openings].max() < .285-.009
hot=ramp(.37,.205,hole)
ember=tint((248,82,13),(.125+.875*hot)*(1+wear*.38))
overlay(openings,ember,.47+3*ramp(.25,.372,hole),.85,.62,.05)
iron((np.minimum(a,b)<.044)&(np.maximum(a,b)>.278),
     np.minimum(.044-np.minimum(a,b),np.maximum(a,b)-.278),
     np.hypot(np.minimum(a,b),np.maximum(a,b)-.394)*.55)
write('vent',slate,h,ao,rough,metal)

# Perimeter spline, oriented along the wall.
t=y
lip=ramp(.00,.077,np.minimum.reduce([t,1-t,abs(t-.26),abs(t-.84)]))
dot=np.hypot(((x*3)%1-.5)*2.6,t-.54)
bolt=ramp(.171,.076,dot)
rail=tint((99,79,73),(.443+.557*lip)*(1+wear))+tint((87,61,28),bolt)
write('rail',rail,3.36*lip+2.38*bolt+.31*ash,.55+.4*lip,.49+.08*fine-.22*bolt,.82+bolt*.12)

palette=[(57,53,62),(82,74,79),(117,105,102),(29,21,23),
         (112,60,41),(139,69,43),(160,87,45),(109,58,34),
         (72,61,61),(208,129,51),(199,50,30),(146,139,137),
         (183,86,43),(99,38,23),(255,143,33),(53,44,43)]
slot=(4*x).astype(int)+4*(3-(4*y).astype(int))
metal=np.isin(slot,[8,9,11,12,15])
grain=noise(328,.046)*np.isin(slot,[6,7,13])
scale=ramp(.12,.73,cloud+.65*noise(41))*metal
colour=np.array(palette)[slot]/255*(1+wear+.226*grain-.18*scale)[...,None]
colour+=tint((12,-3,-12),scale)
write('smithy',colour,.653*cloud+.223*fine-.64*pit+.518*grain-.289*scale,
      .97-.189*pit,.705-.365*metal+.171*scale+.067*fine,.94*metal-.22*scale)
