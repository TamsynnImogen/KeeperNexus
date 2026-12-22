"""Midnight basalt flags, birch parade boards, a steel muster star and the armoury atlas."""
from pathlib import Path
import runpy
import numpy as np

common = runpy.run_path(str(Path(__file__).resolve().parents[1]/'room_pbr.py'),
                        init_globals={'room':'barracks','seed':4012})
x,y,noise,ramp,write,studio_material,rng = (common[k] for k in
    ('x','y','noise','ramp','write','studio_material','rng'))

fine=noise(331)
grain=noise(141)
cloud=.57*noise(6)+.34*noise(16)+.18*noise(44)
pit=ramp(.69,1.37,grain+.3*fine)
wear=.118*cloud+.061*fine-.152*pit
# Long fibres for the timber, stretched along the image rows.
fibre=noise(18,9.)*.6+noise(47,7.)*.3+.2*fine

a,b=abs(x-.5),abs(y-.5)
d=.5-np.maximum(a,b)
along=np.minimum(a,b)
BASALT=np.array([55,61,88])
PALE=np.array([158,158,166])
BRASS=np.array([206,152,58])
STEEL=np.array([176,181,190])
BIRCH=np.array([184,138,84])

def flags(cols,rows,lo=0.,hi=1.,seed=0):
    """Hand-hewn flags in staggered columns between rows lo and hi."""
    u=x*cols
    col=np.floor(u)
    v=(y-lo)/(hi-lo)*rows+.5*(col%2)
    row=np.floor(v)
    fu,fv=u-col,v-row
    joint=np.minimum(np.minimum(fu,1-fu)/cols,np.minimum(fv,1-fv)*(hi-lo)/rows)
    key=(col*7.3+row*13.1+seed)%1.
    tone=.3*np.sin(key*53.)+.1*np.cos(key*91.)
    joint=joint+.004*cloud-.007*pit
    lip=ramp(0,.022,joint)
    chip=ramp(.0045,.0,joint-.0075+.005*fine)*ramp(.2,.6,noise(23))
    colour=BASALT*(.42+.58*lip+wear+.16*tone)[...,None]
    colour+=(PALE-colour)*(.42*chip)[...,None]
    height=3.4*lip+.55*cloud+.24*fine-.6*pit+.25*tone
    ao=.55+.42*lip
    return colour,height,ao

def frame(colour,height,ao):
    """A thin bevelled rim with butterfly dovetails at the middle of each side."""
    rim=ramp(.0,.012,d)*(1-ramp(.026,.03,d))
    groove=np.exp(-((d-.032)/.005)**2)
    colour*=(1-.45*groove)[...,None]
    colour+=(BASALT*1.18*(.9+wear)[...,None]-colour)*rim[...,None]
    height+=1.6*rim-1.2*groove
    ao*=1-.35*groove
    # Brass butterfly keys bridge the joint at the centre of each edge.
    bow=np.maximum(abs(d-.03)-(.006+.42*along),along-.032)
    brass=bow<0
    colour[brass]=(BRASS*(.85+wear+.25*ramp(-.006,0,bow))[...,None])[brass]
    height[brass]+=2.6
    return brass

def save(name,colour,height,ao,metal=None,gloss=None):
    if metal is None: metal=x*0.
    rough=.86+.05*grain if gloss is None else gloss
    write(name,np.clip(colour/255,0,1),height,ao,rough,metal)

# Plain field: staggered three by three slate flags.
colour,height,ao=flags(3,3)
brass=frame(colour,height,ao)
save('slate',colour,height,ao,.94*brass,np.where(brass,.38,.84+.06*grain))

# Parade edge. Image rows near y=0 face the room boundary.
colour,height,ao=flags(3,2,.40,1.,seed=.37)
plank=(y>.155)&(y<.385)
row=np.floor((y-.155)/.0767)
ends=(x*2.2+.37*row)%1.
board=np.minimum(np.minimum((y-.155)%.0767,.0767-(y-.155)%.0767),np.minimum(ends,1-ends)/2.2)
wood=BIRCH*(.78+.13*fibre+wear+.06*np.sin(row*5.1))[...,None]*(.55+.45*ramp(0,.006,board))[...,None]
colour=np.where(plank[...,None],wood,colour)
height=np.where(plank,1.8*ramp(0,.007,board)+.4*fibre,height)
ao=np.where(plank,.7+.28*ramp(0,.008,board),ao)
nails=np.zeros_like(plank)
# Iron nails near each board end.
for e in (.022,.978):
    for k in (-1,1):
        nx=np.abs(((ends-e+.5)%1-.5)/2.2)
        ny=np.abs((y-.155)%.0767-.0383-k*.018)
        nails|=plank&(np.hypot(nx,ny)<.0062)
colour[nails]=np.array([62,60,66])
height[nails]+=1.5
chev=(y>.03)&(y<=.155)
stripe=((x*9.+abs(y-.0925)*9.)%1.)<.5
band=np.exp(-((y-.03)/.006)**2)+np.exp(-((y-.155)/.006)**2)
gold=chev&stripe
colour=np.where(chev[...,None],np.where(stripe[...,None],BRASS*(.92+wear)[...,None],np.array([30,29,36])*(1+wear)[...,None]),colour)
height=np.where(chev,1.2+1.1*gold-.8*band,height)
ao=np.where(chev,.82-.3*band,ao)
brass=frame(colour,height,ao)
metal=.92*(brass|gold)
save('parade',colour,height,ao,metal,np.where(metal>0,.36+.1*fine,np.where(plank,.68+.08*fibre,.84+.06*grain)))

# Muster star: birch cross boards, a raised steel sunburst and crossed brass spears.
colour,height,ao=flags(3,3,seed=.71)
px,py=x-.5,y-.5
r=np.hypot(px,py)
ang=np.arctan2(py,px)
cross=(np.minimum(a,b)<.062)&(r>.2)
boardEdge=.062-np.minimum(a,b)
colour=np.where(cross[...,None],BIRCH*(.8+.12*fibre+wear)[...,None]*(.6+.4*ramp(0,.008,boardEdge))[...,None],colour)
height=np.where(cross,1.5*ramp(0,.008,boardEdge)+.3*fibre,height)
star_r=.25+.17*np.abs(((ang/(2*np.pi)*16.)%1.)*2-1)**1.4
star=r<star_r
facet=np.cos(ang*16.)
lip=ramp(0,.02,star_r-r)
colour=np.where(star[...,None],STEEL*(.55+.25*facet+.25*lip+wear)[...,None],colour)
height=np.where(star,2.5+2.4*lip+.6*facet,height)
ao=np.where(star,.8+.15*lip,ao*(1-.25*np.exp(-((r-star_r)/.012)**2)))
disc=r<.195
ring=np.exp(-((r-.19)/.008)**2)
colour=np.where(disc[...,None],np.array([42,44,58])*(1+wear)[...,None],colour)
colour+=(STEEL*.9-colour)*ring[...,None]
height=np.where(disc,3.6+.4*cloud,height)+2.*ring
# Two spears cross at the centre of the star.
spear=np.zeros_like(x,dtype=bool)
spearH=x*0.
for s in (-1,1):
    t=(s*px+py)/np.sqrt(2)
    n=(px-s*py)/np.sqrt(2)
    shaft=(abs(n)<.0095)&(abs(t)<.33)
    leaf=t-.3
    head=(leaf>=0)&(leaf<.13)&(abs(n)<.03*np.sin(np.clip(leaf/.13,0,1)**.55*np.pi)+.003)
    butt=((abs(t-.27)<.01)|(abs(t+.33)<.014))&(abs(n)<.019)
    spear|=shaft|head|butt
    spearH=np.where(head,5.2-30*abs(n),np.where(shaft|butt,4.9+.3*np.cos(n*140),spearH))
colour=np.where(spear[...,None],BRASS*(.9+wear+.15*np.cos(np.arctan2(py,px)*2))[...,None],colour)
height=np.where(spear,spearH,height)
# The split diamond takes the keeper's colour in the shader.
gem=(abs(px)/.052+abs(py)/.074<1)
colour[gem]=np.array([226,222,214])
height[gem]=6.2-8*abs(px[gem])
brass=frame(colour,height,ao)
metal=.93*(star|spear|brass|(ring>.5))
save('sunburst',colour,height,ao,metal,np.where(metal>0,.33+.12*fine,.84+.06*grain))

# Basalt, pale stone, iron plate, timber, birch, leather, ochre cloth,
# steel, brass, owner lacquer, forged iron, map terrain, river and black wool.
palette=[(55,61,88),(78,84,110),(156,154,160),(38,38,46),
         (84,56,38),(184,138,84),(116,74,42),(218,154,42),
         (172,176,184),(206,152,58),(226,222,214),(72,72,82),
         (126,118,74),(152,130,102),(66,112,146),(36,35,42)]
slot=(4*x).astype(int)+4*(3-(4*y).astype(int))
metal=np.isin(slot,[3,8,9,11])
wood=np.isin(slot,[4,5,6])
cloth=np.isin(slot,[7,15])
weave=noise(256,1.)*.5+noise(256,1.)*.5
tone=wear+np.where(wood,.22*fibre,np.where(cloth,.09*weave,.06*grain))
height=np.where(cloth,.16*weave+.12*cloud,.74*cloud+.28*fine-.6*pit+.5*fibre*wood)
write('armoury',np.array(palette)[slot]/255*(1+tone)[...,None],height*(1-.6*metal),
      .95-.2*pit,np.where(cloth,.93,.78-.42*metal+.05*grain),.93*metal)
