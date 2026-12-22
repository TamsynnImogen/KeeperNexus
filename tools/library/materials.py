"""Riven slate, brass and ivory feather mosaic, guilloche and book bindings."""
from pathlib import Path
import runpy
import numpy as np

common = runpy.run_path(str(Path(__file__).resolve().parents[1]/'room_pbr.py'),
                        init_globals={'room':'library','seed':31791})
x,y,noise,ramp,write,studio_material = (common[k] for k in
    ('x','y','noise','ramp','write','studio_material'))

def tint(rgb, value):
    return np.array(rgb)/255 * value[...,None]

cloud = .57*noise(8)+.31*noise(24)+.2*noise(65)
fine = noise(360)
scratch = noise(107,.1)
veins = np.exp(-((noise(6)+.28*cloud+.022*fine)/.049)**2)
pit = ramp(.84,1.48,noise(160)+.27*fine)
tile = (x*3).astype(int)+3*(y*3).astype(int)
# Chip the perimeter of each flag. Fine fissures catch dust in the recesses.
chip = ramp(.34,1.3,noise(58)+.31*fine)
u0,v0 = abs((x*3+.5)%1-.5),abs((y*3+.5)%1-.5)
edge = np.minimum(np.minimum(u0,v0),.7*(u0+v0-.052))
edge += .006*cloud+.006*fine-.017*pit-.027*chip
bevel = ramp(-.004,.051,edge)
wear = np.exp(-((edge-.027)/.017)**2)
fracture = np.exp(-((noise(8)+.21*noise(26)+.023*fine)/.035)**2)*ramp(-.1,.45,cloud)
patina = ramp(.05,.86,noise(5)+.27*noise(42))
tone = 1+.217*cloud+.085*fine+.146*veins-.17*pit+.39*wear-.39*fracture
stone = tint((71,72,91),tone*(.38+.62*bevel)*np.array([.87,1.07,.93,1.1,.91,.81,.96,.86,1.05])[tile])
stone += tint((21,10,1),patina*bevel)
height = 4.6*bevel+1.75*cloud+.18*fine-.78*pit-.33*veins-.97*fracture+.45*wear
ao = .42+.55*bevel-.16*pit-.18*fracture
rough = .53+.117*cloud+.047*fine+.25*(1-bevel)+.09*patina
write('slate',stone,height,ao,rough,np.zeros_like(x))

# Each feather has two vanes and an engraved rachis, with alternating lengths.
u,v = x-.5,y-.5
r = np.hypot(u,v)
a = np.arctan2(v,u)
t = (a+np.pi/8)%(np.pi/4)-np.pi/8
p,q = r*np.cos(t),r*np.sin(t)
length = .378+.045*np.cos(8*(a-t))
s = np.clip((p-.081)/(length-.081),0,1)
width = .054*np.sin(np.pi*s)**.77
ink = (r<.334)
rim = (abs(r-.335)<.012)|(abs(r-.312)<.003)|(abs(r-.082)<.011)
shaft = (abs(q)<.005)&(p<length)&(p>.068)
barb = np.sin(218*(p-1.25*abs(q)))
vane = (abs(q)<width)&(abs(q)>.007)&(barb>-.93)
star = (r<.052)&(abs(u)*1.54+abs(v)<.052)&(abs(u)>.003)
gilt = rim|shaft|star
mask = ink|gilt|vane
mosaic = tint((36,45,115),tone)
mosaic[vane] = tint((227,194,137),1+.092*cloud+.086*barb+.105*np.sign(q))[vane]
mosaic[gilt] = tint((224,154,62),1+.09*fine+.125*cloud)[gilt]
write('windrose',np.where(mask[...,None],mosaic,stone),
      np.where(mask,4.6+.15*fine+1.55*gilt+vane*(1.28+.35*barb),height),
      np.where(mask,.97,ao),np.where(mask,.43-.15*gilt+.047*fine,rough),.87*gilt)

# An over-under ribbon, sampled along each exposed side of the room.
# A separate corner boss in the bottom half turns the braid through 90 degrees.
h = (y-.25)*2
wave = .209*np.sin(x*4*np.pi)
over = np.where(np.cos(x*4*np.pi)>0,wave,-wave)
under = -over
ivory = (abs(h-wave)<.083)&((wave==over)|(abs(h-over)>.122))
lapis = (abs(h+wave)<.083)&((under==wave)|(abs(h-over)>.122))
wire = (abs(abs(h)-.396)<.035)|(abs(abs(h-over)-.093)<.016)
wire |= (abs(abs(h-under)-.093)<.016)&(abs(h-over)>.123)
cx,cy = abs(x-.5),abs(y-.75)*2
boss = y>.5
diamond = (cx*1.55+cy<.31)&(cx>.023)
wire = np.where(boss,diamond|(abs(np.maximum(cx,cy)-.394)<.041),wire)
ivory &= ~boss
lapis |= boss
ribbon = tint((41,35,49),tone)
for mask2,col in [(lapis,(47,62,157)),(ivory,(209,182,135)),(wire,(196,128,51))]:
    ribbon[mask2] = tint(col,1+.111*cloud+.069*fine)[mask2]
write('braid',ribbon,1.6*wire+1.15*ivory+.9*lapis+.19*fine,.84+.13*(wire|ivory|lapis),
      .55-.24*wire+.065*cloud,.89*wire)

palette = [(61,59,75),(88,86,109),(48,64,148),(31,22,30),
           (140,43,40),(22,100,94),(58,45,108),(115,61,35),
           (123,71,31),(203,135,54),(216,39,41),(243,183,81),
           (76,39,26),(239,209,157),(255,180,54),(28,23,39)]
slot = (x*4).astype(int)+4*(3-(y*4).astype(int))
metal = np.isin(slot,[8,9,11])
wood = (slot==7)|(slot==12)
stone = slot<=2
grain = .19*scratch+.067*np.sin(519*y+4*cloud+scratch)
tone = 1+.145*cloud+.071*fine-.126*pit+np.where(wood,grain,np.where(stone,.15*veins,.04*scratch))
height = .52*cloud+.156*fine-.33*pit+np.where(wood,1.54*grain,.21*veins)
write('bindings',np.array(palette)[slot]/255*tone[...,None],np.where(metal,.32*height,height),
      .98-.14*pit,np.where(metal,.32,np.where(stone,.66,.51))+.059*cloud+.05*fine,.93*metal)
