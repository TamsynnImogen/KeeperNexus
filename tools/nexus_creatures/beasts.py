"""Custom creature centre lines, sections, sets of legs and sweep profiles."""
from math import cos,sin,pi,tau,copysign
import numpy as np
from plate import Plate

SIDES=((1,'.L'),(-1,'.R'))

def rig(m,kind,pelvis,chest,head):
    m.kind=kind
    m.bone('Pelvis','Root',*pelvis)
    m.bone('Spine','Pelvis',*((np.array(pelvis)+chest)/2))
    m.bone('Chest','Spine',*chest)
    m.bone('Head','Chest',*head)
    return m

def demon(c):
    m=rig(Plate(c,88,411,25,103,495,110),'human',(0,93,0),(0,57,-6),(0,43,-22))
    m.meta={'heavy':True}
    m.sweep('Chest',[(31,12,17),(35,30,25),(46,36,32),(54,39,34),(70,45,41),(84,46,43),(96,42,40),(102,34,33),(103,26,25)],52,1.8,chain=[('Spine',60,12),('Pelvis',85,12)])
    m.sweep('Head',[(27,4,6,0,-23),(29,12,12,0,-24),(35,15,17,0,-25),(42,14,18,0,-27),(48,17,16,0,-30),(52,13,11,0,-31),(55,6,7,0,-30)],32,1.4,face=True)
    for s,tag in SIDES:
        b=m.bone('Arm'+tag,'Chest',s*34,45)
        f=m.bone('Fore'+tag,b,s*55,67,-3)
        hand=m.bone('Hand'+tag,f,s*65,88,-7)
        m.sweep(b,[(37,4,5,s*29),(42,10,11,s*33),(48,11,11,s*40),(59,8,9,s*49),(67,6,8,s*55,-3),(78,6,7,s*59,-5),(86,6,5,s*63,-7),(92,10,9,s*65,-8),(100,10,10,s*65,-9),(102,8,8,s*65,-9)],20,2,chain=[(f,67,6),(hand,88,3)])
        m.path('Head','tooth',[(s*8,48,-42),(s*10,45,-45),(s*10,40,-46)],[2,1.7,.1])
        m.path('Head','bone',[(s*8,33,-22),(s*29,26,-21),(s*51,18,-19),(s*70,14,-16)],[3.25,2.4,1.41,.14],12)
        m.socket('Pendant'+tag)
        for i in range(6):
            m.oval('Head','brass',m.pos(s*66,16+i*2,-16),np.array([.72,.74,1.45])*m.k,6,4)
        p=np.array(m.pos(s*66,43,-16))
        m.oval('Head','iron',p,(10,10,10),12,8)
        for i in range(7):
            t=i*tau/7
            m.spike('Head','brass',p+[8*cos(t),0,8*sin(t)],p+[16*cos(t),-3,16*sin(t)],3)
        m.socket()
    m.socket('Piercing')
    m.tube('Pelvis','brass',[m.pos(7*cos(t),93+5*sin(t),-42) for t in np.linspace(0,tau,18)],[1.3]*18)
    m.socket()
    return m

def wraith(c):
    if c=='floating_spirit':
        m=rig(Plate(c,67,267,44,135,324,148),'spirit',(0,120,0),(0,90,0),(0,65,0))
        def shape(x,y,d,t):
            a=x/45
            b=(y-89)/45
            return x*(1+.2*abs(b)**6),y-4*b*(1-a*a)+4*b*abs(a)**4,d
        m.sweep('Chest',[(45,38,1),(49,39,10),(55,40,17),(67,43,24),(88,45,28),(110,43,24),(126,40,16),(131,39,9),(134,38,1)],48,1.65,.015,curve=shape,chain=[('Pelvis',110,17)])
    else:
        m=rig(Plate(c,39,280,53,142,320,161),'spirit',(0,118,15),(0,80,5),(0,92,-5))
        m.sweep('Head',[(52,6,7),(57,17,15),(67,24,23),(82,26,25),(94,23,21,0,-5),(103,20,19,0,-8),(116,14,14,0,-10),(128,12,10,0,-9),(141,1,1,0,-8)],36,2,.03,face=True)
        for j in range(6):
            m.bone('Tail'+str(j),'Head' if j==0 else 'Tail'+str(j-1),0,80,17+j*18)
        for i in range(9):
            for j in range(6):
                def pt(k):
                    return (sin(i*2.4+k*.3)*(17-1.6*k),80+cos(i*2.4+k*.41)*(19-k)+4*sin(k),12+k*(13+i))
                rr=9-i*.5
                m.path('Tail'+str(j),'smoke' if i%2 else 'chitin',[pt(j-.13),pt(j+.5),pt(j+1.13)],[rr*(1-j/6),rr*(1-(j+.5)/6),max(.08,rr*(1-(j+1)/6))],8)
    return m

def tendril(c):
    m=rig(Plate(c,56,247,82,202,300,211),'tendril',(0,191,0),(0,179,0),(0,174,0))
    parent='Root'
    for i in range(6):
        parent=m.bone('Link'+str(i),parent,0,188-i*18,10*sin(.99*i))
    m.sweep('Link5',[(82,2,3,0,-12),(86,10,9,0,-11),(92,11,13,0,-10),(108,9,10,0,-5),(128,12,12,0,4),(147,14,13,0,10),(166,19,18,0,7),(183,28,26),(195,30,27),(198,23,24)],36,1.5,.05,chain=[('Link'+str(i),188-i*18,10) for i in (4,3,2,1,0)])
    for j in range(8):
        a=tau*j/8
        m.path('Link0','olive',[(r*cos(a),y,r*sin(a)) for r,y in [(7,182),(19,185),(31,191),(38,198)]],[13,11,8,3],12)
        m.path('Link0','bone',[(r*cos(a),y,r*sin(a)) for r,y in [(33,191),(40,196),(45,202)]],[5,3,.08])
    for j in range(10):
        b='Link'+str(min(5,j//2+1))
        y=177-9*j
        for s,tag in SIDES:
            x=s*(9+.12*(y-92))
            d=10*sin((188-y)/18)
            m.path(b,'bone',[(x,y,d),(x*1.18,y-2,d+3),(x*1.38,y-5,d+6)],[3,2,.1])
    m.path('Link5','bone',[(0,89,-19),(0,93,-30),(0,104,-38),(0,116,-40)],[7,6,3,.1],14)
    return m

def bird(c):
    m=rig(Plate(c,70,280,34,133,332,145),'flyer',(0,100,7),(0,77,0),(0,61,-8))
    m.sweep('Chest',[(53,8,8,0,-4),(63,15,17,0,-4),(80,21,23),(93,20,22,0,3),(106,15,16,0,6),(113,6,8,0,7)],28,2,.03,chain=[('Pelvis',98,8)])
    m.sweep('Head',[(34,2,3,0,-4),(42,11,11,0,-8),(51,14,14,0,-10),(59,13,13,0,-11),(68,16,13,0,-9),(75,6,6,0,-8)],28,2,face=True)
    m.path('Head','chitin',[(0,55,-21),(0,56,-27),(0,60,-30)],[4,3,.05])
    for s,tag in SIDES:
        wing=m.bone('Wing'+tag,'Chest',s*14,69,1)
        m.sweep(wing,[(63,3,4,s*14,2),(74,8,8,s*21,3),(87,10,8,s*27,7),(103,9,6,s*35,11),(118,7,4,s*43,14),(130,5,2,s*50,15),(132,1,1,s*56,16)],16,2)
        for j in range(6):
            m.path(wing,'olive' if j%2 else 'smoke',[(s*27,84,10),(s*(28+3*j),105,13),(s*(33+4*j),121+j*2,17)],[3.4,3,.12],8)
        m.bone('Leg0'+tag,'Pelvis',s*9,101,4)
        m.sweep('Leg0'+tag,[(99,6,7,s*9,4),(111,5,6,s*10,4),(120,2,2,s*10,5),(130,2,3,s*11,1),(133,4,6,s*11,-2)],12,2)
        for j in (-1,0,1):m.path('Leg0'+tag,'leather',[(s*11,130,1),(s*11+j*4,131,-5),(s*11+j*6,133,-9)],[1.5,1,.12])
    m.bone('Tail0','Pelvis',0,94,14)
    for j in range(-4,5):
        m.path('Tail0','olive',[(0,92,10),(j*2,100,30),(j*4,108,53-abs(j)*3)],[4,4,.3],10,.45)
    return m

def arthropod(c):
    # Full body, including the abdomen and leg coxae, built around the dorsal axis.
    if c=='fly':
        m=rig(Plate(c,43,270,65,159,328,170),'flyer',(0,122,10),(0,95,0),(0,81,-6))
        m.sweep('Chest',[(81,7,8),(86,14,14),(101,17,16),(112,13,14,0,6),(128,11,12,0,11),(141,8,8,0,15),(159,1,1,0,18)],28,2,.04,chain=[('Pelvis',116,9)])
        m.sweep('Head',[(65,6,7,0,-10),(68,14,13,0,-10),(76,17,15,0,-12),(87,13,13,0,-11),(95,5,6,0,-11)],28,1.5)
        for s,tag in SIDES:
            m.sweep('Head',[(68,1,1,s*10,-17),(72,5,5,s*11,-20),(78,6,5,s*11,-21),(85,2,2,s*11,-20)],16,1)
            wing=m.bone('Wing'+tag,'Chest',s*9,92,5)
            m.sweep(wing,[(13,2,1,s*70,28),(19,13,2,s*63,25),(34,16,3,s*56,22),(53,14,3,s*43,17),(72,10,2,s*27,11),(91,3,1,s*11,6)],16,3,uvfun=lambda u,y,b,t:(175-abs(u)*1.08,15+(y-14)*.82))
            m.path('Head','coal',[(s*5,69,-13),(s*9,45,-15),(s*17,25,-18),(s*28,7,-16)],[1.2,.85,.54,.08])
        root,r,legs=96,10,3
    elif c=='bug':
        m=rig(Plate(c,180,438,61,109,495,117),'insect',(0,85,18),(0,83,-15),(0,90,-33))
        m.sweep('Chest',[(61,8,10),(63,18,22),(68,28,32),(78,38,41),(86,43,44),(89,41,42),(91,38,39),(99,28,32),(102,13,16)],44,1.3,uvfun=lambda x,y,b,t:(61+x*.83,46+min(1,(y-60)/23)*sin(t)*36),chain=[('Pelvis',95,10)])
        m.sweep('Head',[(81,5,5,0,-31),(85,12,11,0,-36),(92,14,12,0,-39),(100,9,9,0,-40),(103,4,5,0,-40)],24,1)
        for s,tag in SIDES:
            m.path('Head','chitin',[(s*8,91,-46),(s*25,78,-52),(s*38,69,-54),(s*42,61,-55)],[1.6,1.2,1,.1])
        root,r,legs=91,25,3
    else:
        child=c=='spiderling'
        maiden=c=='maiden'
        if maiden:
            m=rig(Plate(c,65,296,7,130,353,147),'insect',(0,82,23),(0,53,-7),(0,26,-13))
            m.sweep('Pelvis',[(57,7,9,0,20),(61,18,21,0,25),(74,26,29,0,29),(89,27,30,0,31),(104,20,23,0,33),(114,4,8,0,34)],28,2,uvfun=lambda x,y,b,t:(296+x,y))
            m.sweep('Chest',[(23,6,6,0,-12),(31,12,9,0,-11),(38,10,8,0,-11),(47,7,7,0,-10),(57,13,12,0,-7),(69,17,15,0,-4),(79,12,10),(88,6,6)],24,2,.05,chain=[('Spine',48,7),('Pelvis',64,6)])
            m.sweep('Head',[(8,2,2,0,-10),(11,6,6,0,-12),(16,8,8,0,-13),(21,6,6,0,-14),(26,3,3,0,-14)],20,1,face=True)
            for s,tag in SIDES:
                m.bone('Arm'+tag,'Chest',s*10,33,-10)
                m.bone('Fore'+tag,'Arm'+tag,s*17,47,-11)
                m.sweep('Arm'+tag,[(29,2,2,s*9,-10),(33,5,6,s*11,-10),(46,3,4,s*17,-11),(59,4,4,s*23,-15),(70,2,2,s*27,-19),(78,.4,.4,s*25,-23)],12,3,chain=[('Fore'+tag,47,4)])
                for j in range(3):
                    m.path('Head','chitin',[(s*5,15+j*3,-12),(s*(9+j),9+j*3,-5),(s*(8+j*2),5+j*3,1)],[1.6,1,.1])
            root,r,legs=72,15,4
        else:
            f,b,y,ground,rad=(60,283,40,138,21) if child else (86,420,12,78,29)
            m=rig(Plate(c,f,b,y,ground,b+60,ground+6),'insect',(0,y+rad,16),(0,y+rad+7,-4),(0,y+rad+9,-20))
            m.sweep('Pelvis',[(y+1,5,7,0,18),(y+4,rad*.58,rad*.7,0,18),(y+rad*.5,rad*.89,rad*.97,0,19),(y+rad*.92,rad,rad*1.12,0,20),(y+rad*1.42,rad*.84,rad*.94,0,21),(y+rad*1.8,rad*.45,rad*.51,0,22),(y+rad*1.9,3,5,0,22)],32,1.8)
            root=y+rad+8
            r=rad*.54;legs=4
            m.sweep('Chest',[(root-r,5,5),(root-r*.5,r,r*1.12),(root+6,r*1.05,r*1.2),(root+r,6,8)],24,2)
            m.sweep('Head',[(root-11,4,4,0,-14),(root-8,11,11,0,-17),(root+2,14,13,0,-18),(root+10,9,9,0,-20),(root+13,3,3,0,-19)],24,2)
            for j in (-3,-2,-1,1,2,3):
                m.oval('Head','ruby' if child else 'pupil',m.pos(3*j,root+1-abs(j),-31+.43*j*j),(3,2.4,3),8,5)
    for s,tag in SIDES:
        if c!='fly':
            d={'bug':-46,'maiden':-13}.get(c,-26)
            for j in (0,1):
                m.path('Chest' if c=='maiden' else 'Head','bone' if j else 'chitin',[(s*(7+j*3),root+5,d),(s*(9+j*2),root+12,d-6),(s*(5+j),min(m.base,root+21),d-9)],[3.5,2.6,.1])
        for i in range(legs):
            a=i/(legs-1)*2-1
            dx=(1-abs(a)*.29)*s
            narrow=c=='fly'
            h=m.base-root
            z=root-(h*.31 if not narrow else -3)
            span={'fly':25,'spider':75,'spiderling':51,'maiden':58,'bug':51}[c]
            p=(s*r*.56,root,a*r)
            q=(dx*span*.63,z,a*span*.7)
            end=(dx*span,m.base-(14 if narrow else 0),a*span)
            leg=m.bone(f'Leg{i}'+tag,'Chest',*p)
            knee=m.bone('Knee'+leg,leg,*q)
            rad={'fly':1.3,'spider':3.6,'spiderling':3.4,'maiden':4.1,'bug':4.3}[c]
            mat='chitin' if c!='maiden' else 'sinew'
            def along(b,start,end,coeff):
                p,q=np.array(start),np.array(end)
                m.path(b,mat,[p+(q-p)*t for t in (0,.16,.52,.84,1)],np.array(coeff)*rad,9)
            along(leg,p,q,(1.21,.93,.74,1.13,1))
            mid=(dx*span*.9,z+(end[1]-z)*.49,a*span*.88)
            along(knee,q,mid,(1.02,1.11,.75,.63,.68))
            along(knee,mid,end,(.76,.65,.45,.22,.045))
            m.oval(knee,'shell',m.pos(*q),np.array([1.09,1.12,1.04])*rad*m.k,8,4)
            if not narrow:m.path(knee,'chitin',[q,(q[0]+s*rad*1.5,z-rad*1.55,q[2])],[rad*.73,.12])
    return m

def beast(c):
    if c=='bile_demon':return demon(c)
    if c in ('ghost','floating_spirit'):return wraith(c)
    if c=='bird':return bird(c)
    if c=='tentacle':return tendril(c)
    if c in ('bug','spider','spiderling','fly','maiden'):return arthropod(c)
    return saurian(c)

def saurian(c):
    dragon=c=='dragon'
    dog=c=='hell_hound'
    if dragon:
        m=rig(Plate(c,40,226,44,230,280,239),'quad',(0,170,8),(0,133,-2),(0,66,-12))
        m.sweep('Chest',[(58,8,9,0,-13),(75,8,10,0,-7),(92,9,11),(110,11,12,0,5),(133,12,15,0,5),(150,14,17,0,3),(168,18,19),(181,16,17,0,4),(188,8,9,0,6)],28,3,chain=[('Spine',137,19),('Pelvis',159,14)])
        m.sweep('Head',[(45,2,3,0,-12),(49,9,13,0,-15),(55,11,16,0,-18),(61,9,19,0,-21),(66,6,16,0,-21),(70,5,9,0,-19)],24,1.5,uvfun=lambda x,y,b,t:(153-16*sin(t),y))
        m.bone('Jaw','Head',0,62,-16)
        m.path('Jaw','olive',[(0,64,-16),(0,69,-28),(0,70,-40)],[5,5,1.6],12,.65)
        for s,tag in SIDES:
            m.path('Head','bone',[(s*7,52,-12),(s*10,48,-4),(s*13,43,4)],[3,2,.1])
            m.oval('Head','flame',m.pos(s*8,55,-26),(1.34,1.27,.76),8,4)
            wing=m.bone('Wing'+tag,'Chest',s*10,90,6)
            m.sweep(wing,[(68,1,1,s*11,3),(82,5,5,s*15,9),(100,9,4,s*19,17),(117,12,4,s*20,27),(136,12,3,s*21,33),(149,10,2,s*22,38),(162,8,1,s*23,42)],16,3,curve=lambda x,y,d,t:(x,y-max(0,y-118)*.43*abs(sin(t*2)),d+sin(t*6)*1.5))
            for j in range(3):
                m.path(wing,'smoke',[(s*11,71,4),(s*(12+4*j),99,18),(s*(13+7*j),128,30),(s*(14+j*8),158,44)],[1.9,1.37,1,.14],7)
        for i in range(11):
            y=72+i*9
            d=8+13*sin(i*.26)
            m.path('Chest' if i<8 else 'Spine','smoke',[(0,y,d-3),(0,y-2,d+3),(0,y-7,d+7)],[3.6,2,.12])
        tail=[(0,171,10),(0,177,23),(2,180,38),(6,179,49),(10,175,60),(14,169,69),(16,158,76)]
        legs=[(0,13,[(158,7,8,4),(172,11,13,2),(183,10,12,-6),(192,7,7,-11),(204,5,6,3),(211,4,5,5),(219,5,6,0),(227,10,13,-8),(230,10,14,-9)])]
    elif dog:
        m=rig(Plate(c,47,396,102,257,490,268),'quad',(0,167,49),(0,173,-31),(0,131,-55))
        m.sweep('Chest',[(34,7,10,0,167),(45,17,21,0,171),(63,22,24,0,174),(94,15,17,0,172),(118,22,25,0,177),(142,24,31,0,176),(155,13,18,0,169)],20,3,
                curve=lambda x,y,d,t:(x,d,98-y),uvfun=lambda x,y,b,t:(y,172+17*sin(t)),chain=[('Spine',100,14),('Pelvis',132,10)])
        # Above sweep runs rump to chest, reverse the weighting order.
        p=m.parts['Body']['weights']
        p['Chest'],p['Pelvis']=p['Pelvis'],p['Chest']
        for s,tag in SIDES:
            b='Head' if s==-1 else m.bone('SecondHead','Chest',12,159,-52)
            h=120 if s==-1 else 149
            x=s*13
            d=-62 if s<0 else -78
            m.sweep(b,[(h-12,5,6,x,d),(h-5,13,14,x,d),(h+7,15,17,x,d+2),(h+15,13,14,x,d+9),(h+25,14,16,x*.84,d+13),(max(177,h+29),12,13,x*.53,-37)],20,3,uvfun=lambda u,y,back,t:(147-11*sin(t),min(170,y-h+121)))
            m.sweep(b,[(h-6,5,7,x,d-13),(h-1,10,15,x,d-17),(h+6,8,14,x,d-18),(h+11,4,9,x,d-17)],16,1.6,uvfun=lambda u,y,back,t:(166-9*sin(t),119+y-h))
            for sign,sd in SIDES:
                m.path(b,'chitin',[(x+sign*8,h-6,d),(x+sign*13,h-13,d+5),(x+sign*15,h-21,d+10)],[5,4,.12])
                m.oval(b,'ruby',m.pos(x+sign*10,h-2,d-13),(1.44,1.47,.86),8,5)
                m.path(b,'bone',[(x+sign*7,h+4,d-26),(x+sign*6,h+12,d-25)],[1.7,.1])
        tail=[(0,162,58),(0,157,78),(0,158,96),(0,157,115),(0,152,130),(0,145,142),(0,131,153)]
        legs=[(0,14,[(158,10,12,-37),(178,13,15,-39),(193,8,8,-38),(211,5,5,-36),(239,4,4,-41),(247,6,7,-43),(256,9,13,-49)]),
              (1,13,[(156,9,12,48),(173,16,17,46),(189,13,14,40),(203,8,9,44),(219,5,6,64),(245,4,5,61),(254,8,12,53),(257,8,12,52)])]
    else:
        m=rig(Plate(c,79,425,165,258,497,265),'quad',(0,215,44),(0,211,-24),(0,191,-49))
        m.sweep('Pelvis',[(174,10,18),(184,25,42),(199,36,55),(218,42,58),(235,35,47),(243,19,31)],36,2.5,.058,chain=[('Chest',210,23)])
        m.sweep('Head',[(165,4,8,0,-39),(173,16,19,0,-40),(184,23,29,0,-47),(193,20,30,0,-50),(204,17,27,0,-51),(214,13,15,0,-50)],28,2,.06)
        m.bone('Jaw','Head',0,201,-55)
        m.path('Jaw','olive',[(0,205,-49),(0,211,-67),(0,209,-79)],[12,10,3],12,.55)
        for s,tag in SIDES:
            m.oval('Head','flame',m.pos(s*14,188,-72),(2.4,2.6,1.5),8,5)
            for j in range(5):
                m.path('Head','bone',[(s*(8+j),194,-76+j*3),(s*(8+j),199,-76+j*3)],[1.44,.1])
            for j in range(8):
                d=-43+j*13
                y=176+abs(j-3)*4
                m.path('Chest' if j<4 else 'Pelvis','smoke',[(s*12,y+6,d),(s*15,y,d+4),(s*18,y-5,d+13)],[6,4,.1])
        tail=[(0,216,40),(0,224,59),(0,227,73),(0,231,88),(0,231,103),(0,228,120),(0,222,134)]
        legs=[(0,33,[(190,9,12,-27),(202,16,21,-25),(216,15,16,-22),(224,13,12,-24),(240,15,17,-38),(251,18,23,-45),(258,18,22,-48)]),
              (1,26,[(201,9,10,38),(210,14,18,39),(227,16,17,31),(243,10,12,40),(251,12,18,31),(258,13,19,30)])]
    for s,tag in SIDES:
        for j,x,rows in legs:
            b=m.bone(f'Leg{j}'+tag,'Pelvis' if j or dragon else 'Chest',x*s,rows[0][0]+6,rows[0][-1])
            ky,_,_,kd=rows[3]
            k=m.bone('Knee'+b,b,x*s,ky,kd)
            def uv(u,y,back,t):
                if dog:return (138 if j==0 else 54)+10*sin(t),y
                return (m.rear-u if back else m.front+u),y
            m.sweep(b,[(y,w,d,s*(x+idx*1.24),depth) for idx,(y,w,d,depth) in enumerate(rows)],16,3.3,chain=[(k,ky,7)],uvfun=uv)
            y,w,d,h=rows[-1]
            for i in range(-1,2):
                xx=s*(x+(len(rows)-1)*1.24)+i*w*.63
                m.path(k,'chitin' if dog else 'bone',[(xx,y-5,h-d*.55),(xx,y-5,h-d),(xx,y,h-d-5)],[w*.29,w*.22,.12],8)
    for j in range(6):
        b=m.bone('Tail'+str(j),'Pelvis' if not j else 'Tail'+str(j-1),*tail[j])
        p,q=np.array(tail[j]),np.array(tail[j+1])
        radius=4 if dog else 12 if dragon else 19
        m.path(b,'hair' if dog else 'scales',[p-.11*(q-p),(p+q)*.5,q+.11*(q-p)],[radius*max(.06,1-(j+k)/6) for k in (0,.53,1)],12)
        if not dog:m.path(b,'smoke',[(p[0],p[1]-radius*(1-j/6)*.81,p[2]),(p[0],p[1]-radius*(1-j/6)-5,p[2]+9)],[3,.1])
    return m
