"""Herringbone oak, a copper sill over plank ends, the barley inset and the tavern atlas."""
from pathlib import Path
import runpy
import numpy as np

common = runpy.run_path(str(Path(__file__).resolve().parents[1]/'room_pbr.py'),
                        init_globals={'room':'tavern','seed':2421})
x,y,noise,ramp,write = (common[k] for k in ('x','y','noise','ramp','write'))

fine=noise(331)
grain=noise(141)
cloud=.57*noise(6)+.34*noise(16)+.18*noise(44)
pit=ramp(.69,1.37,grain+.3*fine)
wear=.1*cloud+.05*fine-.1*pit
OAK=np.array([138,74,40])
OAK2=np.array([162,92,50])
COPPER=np.array([186,98,56])
BRASS=np.array([214,168,76])
SLATE=np.array([58,58,68])

def save(name,colour,height,ao,rough,metal=None):
    write(name,np.clip(colour/255,0,1),height,ao,rough,x*0. if metal is None else metal)

def herringbone():
    """Russet oak boards, two by one, laid in herringbone: eight board widths
    to a slab. Boards form diagonal strips; within a strip each horizontal
    board is followed by a vertical one, and strips repeat every four widths."""
    n=8
    u,v=x*n,y*n
    cx,cy=np.floor(u),np.floor(v)
    d=(cy-cx).astype(int)
    m=(d+1)%4
    strip=np.floor((d+1)/4)
    horizontal=m<2
    x0=np.where(m==0,cx-1,cx)
    y0=np.where(m==3,cy-1,cy)
    fs=np.where(horizontal,(u-x0)/2,(v-y0)/2)
    ft=np.where(horizontal,v-cy,u-cx)
    board=np.where(horizontal,x0*7.3,y0*5.9+3.3)+strip*13.1
    joint=np.minimum(np.minimum(fs,1-fs)*2,np.minimum(ft,1-ft))
    along=np.where(horizontal,u,v)
    # Grain runs along each board.
    streak=.5+.5*np.sin(ft*11+2.5*np.sin(along*1.3+board)+2*noise(9))
    tone=.86+.12*np.sin(board*1.7)+.1*streak+.6*wear
    base=np.where((np.sin(board*2.3)>0)[...,None],OAK,OAK2)
    lip=ramp(0,.08,joint)
    colour=base*(tone*(.72+.28*lip))[...,None]
    colour=np.where((joint<.03)[...,None],np.array([40,22,14]),colour)
    height=1.6*lip+.25*streak+.2*cloud
    return colour,height,.62+.36*lip,.72+.1*grain

colour,height,ao,rough=herringbone()
save('herringbone',colour,height,ao,rough)

# Sill. Image rows near y=0 face the room boundary: a riveted copper strip
# out to y=.075, then a row of round plank ends out to y=.175. The shader
# draws this band within .18 of an exposed edge.
colour,height,ao,rough=herringbone()
metal=x*0.
strip=y<.075
ends=(y>=.075)&(y<.175)
cell=np.floor(x*8)
cx=(cell+.5)/8
r=np.hypot((x-cx)*16,(y-.125)/.05)
rings=.82+.12*np.sin(r*14+noise(30))
endc=OAK2*rings[...,None]*(1-.25*r.clip(0,1))[...,None]
colour=np.where(ends[...,None],endc,colour)
height=np.where(ends,1.2*(1-r.clip(0,1))+.6,height)
ao=np.where(ends,.6+.35*(1-r.clip(0,1)),ao)
cu=COPPER*(1+.15*noise(40)+wear)[...,None]
colour=np.where(strip[...,None],cu,colour)
height=np.where(strip,2.2+.2*noise(60),height)
metal=np.where(strip,.9,metal)
rough=np.where(strip,.35+.1*grain,rough)
for k in range(5):
    d=np.hypot(x-(k+.5)/5,y-.037)
    riv=d<.014
    colour[riv]=COPPER*1.25
    height[riv]+=2.5
ao=ao*(1-.4*np.exp(-((y-.075)/.006)**2))*(1-.3*np.exp(-((y-.175)/.008)**2))
save('sill',colour,height,ao,rough,metal)

# Barley inset: dark slate flags round an octagon with a brass barley sheaf.
rows=3
fu,fv=(x*rows)%1,(y*rows)%1
joint=np.minimum(np.minimum(fu,1-fu),np.minimum(fv,1-fv))
lip=ramp(.005,.03,joint)
colour=SLATE*(.85+.15*lip+wear+.06*noise(25))[...,None]
colour=np.where((joint<.008)[...,None],np.array([24,24,28]),colour)
height=2.*lip+.3*cloud
metal=x*0.
rough=.7+.1*grain
px,py=x-.5,y-.5
oct_=np.maximum(np.maximum(np.abs(px),np.abs(py)),(np.abs(px)+np.abs(py))/1.414)
inside=oct_<.33
colour=np.where(inside[...,None],SLATE*.8*(1+wear+.05*noise(30))[...,None],colour)
height=np.where(inside,.3*cloud,height)
frame=np.abs(oct_-.335)<.012
colour[frame]=BRASS; metal[frame]=.9; height[frame]+=1.5; rough[frame]=.35
sheaf=np.zeros_like(x,dtype=bool)
# Five stalks tied at the waist: ears fan out above the tie and the cut
# stalk ends splay out below it.
waist=.36
for k in range(5):
    t=(k-2)*.24
    for j in range(30):
        s_=j/29
        sx=.5+np.sin(t)*s_*.25
        sy=waist+np.cos(t)*s_*.34
        if s_<.5:
            sheaf|=np.hypot(x-sx,y-sy)<.012
        elif j%2==0:
            for side in (-1,1):
                gx=sx+side*.02*np.cos(t)
                gy=sy-side*.02*np.sin(t)
                sheaf|=np.hypot((x-gx)/.7,(y-gy)/1.3)<.02
    sheaf|=np.hypot(x-(.5+np.sin(t)*.26),y-(waist+np.cos(t)*.36))<.014
    for j in range(12):
        s_=j/11
        sheaf|=np.hypot(x-.5+np.sin(t)*s_*.12,y-waist+s_*.17)<.011
sheaf|=(np.abs(x-.5)<.06)&(np.abs(y-waist-.01)<.018)
colour[sheaf]=BRASS*(1+.15*noise(80)[sheaf,None])
metal[sheaf]=.9; height[sheaf]+=2.; rough[sheaf]=.32
for qx,qy in ((.1,.1),(.9,.1),(.1,.9),(.9,.9)):
    d=np.abs(x-qx)/.04+np.abs(y-qy)/.025
    key=d<1
    colour[key]=BRASS; metal[key]=.9; height[key]+=1.5
save('barley',colour,height,.6+.38*lip,rough,metal)

# Dark stone, stone alternate, russet oak, light oak, dark iron, copper,
# brass, gold, red brick, green cloth, owner colour, lamp glow, fire, bread,
# roast and recess shadow.
palette=[(70,68,76),(88,84,92),(132,70,38),(176,112,62),
         (46,42,44),(186,98,56),(214,168,76),(232,184,72),
         (172,84,58),(46,92,58),(226,222,214),(255,190,90),
         (255,120,40),(206,150,80),(132,62,34),(18,14,12)]
slot=(4*x).astype(int)+4*(3-(4*y).astype(int))
metal=np.isin(slot,[4,5,6,7])
wood=np.isin(slot,[2,3])
cloth=slot==9
fibre=noise(18,9.)*.6+noise(47,7.)*.3+.2*fine
weave=noise(256,1.)*.5+noise(256,1.)*.5
tone=wear+np.where(wood,.2*fibre,np.where(cloth,.09*weave,.07*grain))
height=np.where(cloth,.16*weave+.12*cloud,.74*cloud+.28*fine-.6*pit+.5*fibre*wood)
rough=np.where(cloth,.9,np.where(metal,.3,.75+.05*grain))
write('tavernkit',np.array(palette)[slot]/255*(1+tone)[...,None],height*(1-.6*metal),
      .95-.2*pit,rough,.93*metal)
