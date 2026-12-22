"""Fractured porphyry, chased brass, a spiral of amethyst and velvet."""
from pathlib import Path
import runpy
import numpy as np

common = runpy.run_path(str(Path(__file__).resolve().parents[1]/'room_pbr.py'),
                        init_globals={'room':'scavenger','seed':9302})
x,y,noise,ramp,write,studio_material,rng = (common[k] for k in
    ('x','y','noise','ramp','write','studio_material','rng'))

def tint(rgb, level):
    return np.array(rgb)/255*level[...,None]

fine=noise(311)
cloud=.59*noise(7)+.32*noise(16)+.19*noise(55)
pit=ramp(.62,1.29,noise(134)+.32*fine)
wear=.143*cloud+.071*fine-.157*pit
a,b=x-.5,y-.5
u,v=2*(a+b),2*(a-b)
d=np.minimum(.5-abs((u+.5)%1-.5),.5-abs((v+.5)%1-.5))
d+=.006*cloud-.016*pit
lip=ramp(.006,.044,d)
ring=np.exp(-((d-.041)/.021)**2)
variation=rng.uniform(.81,1.14,(5,5))[np.rint(u).astype(int)+2,np.rint(v).astype(int)+2]
vein=ramp(.057,.007,abs(noise(8)+.18*noise(25)+.09*noise(59)))
stone=tint((95,62,92),(.27+.73*lip)*variation*(1.+wear+.29*ring+.145*vein))
h=3.51*lip+.73*cloud+.28*fine-.52*pit+.3*vein
ao=.41+.54*lip
rough=.66+.067*cloud-.104*ring
metal=np.zeros_like(x)

def save(name):
    write(name,stone,h,ao,rough,metal)

def overlay(mask,colour,relief,gloss=.34,conduct=.89):
    stone[mask]=colour[mask]
    for dst,value in ((h,relief),(ao,.95),(rough,gloss),(metal,conduct)):
        dst[mask]=np.broadcast_to(value,x.shape)[mask]

def brass(distance,width):
    bevel=ramp(width,width*.41,distance)
    mask=distance<width*1.34
    overlay(mask,tint((204,139,72),(.22+.78*bevel)*(1.+wear)),3.2+2.8*bevel+.13*fine,
            .49-.18*bevel+.045*fine)

save('porphyry')
# Three concentric steps recur at the corners and at each side midpoint.
ex,ey=.5-abs(a),.5-abs(b)
edge=np.minimum(ex,ey)
lip=ramp(0,.007,np.minimum(edge,abs(edge-.032)))
overlay(edge<.035,tint((107,81,112),(.48+.52*lip)*(1.+wear)),4.32*lip+.18*fine,.52,.09)
corner=np.hypot(ex,ey)
mid=np.minimum(np.hypot(ex,b),np.hypot(ey,a))
for i in range(3):
    brass(np.minimum(abs(corner-(.192+i*.039)),abs(mid-(.109+i*.035))),.012)
badge=np.maximum(ex,ey)
brass(badge,.094)
overlay(badge<.078,tint((88,58,72),.97+wear),4.54+.19*fine,.4,.41)
brass(abs(ex-.047)*1.53+abs(ey-.047),.031)
save('inlay')

r=np.hypot(a,b)
theta=np.arctan2(b,a)
phase=(theta/(2*np.pi)-2.39*np.sqrt(r/.267))%1.
rib=np.minimum(phase,1.-phase)
shell=r<.272
light=.41+.43*np.sin(phase*np.pi)+.33*ramp(.0,.6,phase)
lines=np.abs(((theta*3.18+2.51*r+phase*.56)%1)-.5)
cell=ramp(.015,.097,lines)
quartz=tint((142,52,210),light*(.62+.38*cell+wear+.115*vein))
overlay(shell,quartz,4.07+2.15*light+.73*cell+.42*cloud+.174*fine,.25+.06*fine,.14)
brass(np.where(shell,rib*(.037+.4*r),1.),.0055)
# Keep the coil inside the roundel.
brass(abs(r-.273),.014)
for dx,dy in ((a,b),(b,a)):
    spoke=abs(dx)*1.93+abs(abs(dy)-.348)
    brass(spoke,.068)
    overlay(spoke<.043,tint((75,37,84),.97+wear),4.1+.1*fine)
save('spiral')

palette=[(49,41,62),(80,66,86),(115,95,116),(28,18,36),
         (65,44,76),(108,77,103),(93,30,69),(141,49,95),
         (112,68,43),(208,143,72),(197,44,41),(243,189,111),
         (76,31,100),(141,56,188),(213,112,255),(56,36,51)]
slot=(4*x).astype(int)+4*(3-(4*y).astype(int))
metal=np.isin(slot,[8,9,11,15])
velvet=np.isin(slot,[6,7])
gem=np.isin(slot,[12,13,14])
lustre=noise(188,.14)*.09
colour=np.array(palette)[slot]/255*(1.+wear+.149*vein+lustre*metal+velvet*.084*fine)[...,None]
write('resonance',colour,.52*cloud+.17*fine-.44*pit+.25*vein+lustre*metal,
      .978-.147*pit,.688-.382*metal-.464*gem+.062*fine,.953*metal+.112*gem)
