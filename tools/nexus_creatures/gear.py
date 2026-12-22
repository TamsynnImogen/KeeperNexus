from math import cos,sin,pi,tau
import numpy as np

def dress(m,c,hands,sh,top,lean,r,w,sole):
    if c=='druid':
        m.socket('Antlers')
        for s in (-1,1):
            m.path('Head','bone',[(s*x,y,-lean+d) for x,y,d in [(7,60,0),(19,59,1),(31,58,2),(38,54,0),(41,48,-3)]],[2.4,2,1.5,1,.1])
            for x,y in [(26,59),(36,56)]:
                m.path('Head','bone',[(x*s,y,-lean+2),((x-2)*s,y-5,-lean)], [1,.1])
        m.socket('Crook')
        p=np.array(hands[1])
        m.tube('Hand.L','wood',[p+np.array([x,y,z]) for x,y,z in [(1,1,-50),(2,1,-30),(0,0,0),(2,1,21),(3,0,34),(6,0,40),(11,0,42),(16,0,40),(19,0,35),(17,0,31),(14,0,32)]],[.9,1.4,1.1,1.4,1.9,2,2.2,2,1.6,1,.14],12)
        m.socket()
        m.sweep('Chest',[(58,9,10,0,1),(66,22,17),(82,32,23),(101,34,21,0,4),(140,30,13,0,14),(164,26,7,0,18),(197,3,2,0,19)],24,fold=.067,uvfun=lambda u,y,b,t:(m.rear-u,y),curve=lambda x,y,d,t:(x,y,d if y<80 else max(d,6)))
    if c=='imp':
        m.socket('Haul sack')
        m.sweep('Chest',[(29,10,11,0,17),(31,12,12,0,17),(36,6,7,0,17),(43,19,16,0,18),(60,31,26,0,20),(79,34,30,0,20),(101,27,23,0,19),(114,13,9,0,19)],28,fold=.028,uvfun=lambda x,y,b,t:(m.rear-x,y))
        m.socket()
    if c=='witch':
        m.sweep('Chest',[(49,18,4,0,9),(57,26,7,0,11),(97,25,5,0,15),(146,34,6,0,20),(173,36,5,0,24),(190,17,4,-12,24)],28,step=5,fold=.08,uvfun=lambda x,y,b,t:(m.rear-x,y))
    if c in ('wizard','time_mage'):
        m.socket('Hat')
        y=top+6
        m.sweep('Head',[(y-39,1,1,-6,-lean),(y-35,4,5,-4,-lean),(y-16,10,10,0,-lean),(y-6,13,13,0,-lean),(y,21,20,0,-lean),(y+2,20,19,0,-lean)],24,fold=.04)
        m.socket()
        m.sweep('Head',[(y,9,6,0,-lean-6),(y+17,10,6,0,-lean-10),(y+31,6,6,0,-lean-12),(y+49,1,2,0,-lean-10)],18,fold=.1)
    if c in ('monk','vampire','time_mage','sorceror'):
        m.patch('Chest',[(sh-22,w*1.12,w*.98,0,4),(sh-17,w*.94,w*.85,0,4),(sh,w*.77,w*.81,0,4),(sh+10,w*.93,w*.68,0,4)],'Collar',n=24,curve=lambda x,y,d,t:(x,y+max(0,-sin(t))*19,d))
    if c in ('barbarian','samurai','dark_mistress','orc','tunneller'):
        col={'barbarian':'pink','samurai':'coal','dark_mistress':'velvet','orc':'cream','tunneller':'hair'}[c]
        if c=='dark_mistress':m.socket('Plume')
        length={'orc':12,'samurai':21,'dark_mistress':16,'barbarian':11,'tunneller':9}[c]
        for i in range(-2,3):
            end=top+(42 if c in ('dark_mistress','tunneller') else -length+3)
            m.path('Head',col,[(i*1.6,top+6,-lean),(i*2,top-length*.67,1-lean),(i*2,top-length+abs(i)*2,9-lean),(i*1.7,end,26-lean)],[2.2,2.5,2,.1])
        m.socket()
    if c in ('horny','knight','dwarfa','tunneller'):
        if c!='horny':m.socket('Helm horns')
        for s in (-1,1):
            if c=='tunneller' and s==1:continue
            length=30 if c=='horny' else 22 if c in ('dwarfa','tunneller') else 17
            dx=length/r
            m.path('Head','bone' if c!='knight' else 'brass',[(s*r*.53,top+6,-lean),(s*length*.69,top+1,-lean),(s*length,top-7,-lean+1),(s*length*(1.07 if c=='horny' else .84),top-13,-lean-3)],[r*.29,r*.2,r*.11,.08],12)
        m.socket()
    if c in ('dwarfa','tunneller'):
        for s in (-1,1):
            m.sweep('Head',[(top+28,6,6,s*6,-lean-11),(top+40,10,8,s*10,-lean-17),(top+49,6,6,s*12,-lean-19),(top+59,5,4,s*13,-lean-21),(top+65,1,1,s*15,-lean-21)],12,fold=.06)
    if c in ('orc','troll'):
        for s in (-1,1):
            m.path('Head','tooth',[(s*9,top+27,-lean-r*.8),(s*11,top+24,-lean-r),(s*12,top+19,-lean-r*1.08)],[2.6,1.6,.08])
    if c in ('archer','thief'):
        m.socket('Quiver' if c=='archer' else 'Purse')
        if c=='archer':
            m.limb('Chest','leather',(-7,10,53),(11,12,81),3.5,4.5,12)
            for i in range(6):
                u=i%3*2
                m.limb('Chest','wood',(9+u,11+i//3*3,78),(16+u,12+i//3*3,90+sin(i)*2),.29,.28,6)
                m.oval('Chest','cream',(15+u,12+i//3*3,88+sin(i)*2),(.64,.67,2),6,4,-.52)
        else:m.oval('Pelvis','leather',(-9,-6,59),(3.3,2.8,4.5),14,8)
        m.socket()
    if c=='archer':
        m.patch('Head',[(9,4,4,-4),(14,11,10,-2),(22,13,12),(25,11,11)],'Cap',n=16)
        m.socket('Feather')
        m.path('Head','cream',[(5,17,0),(-6,11,2),(-14,8,4),(-22,11,6)],[.4,2,1.8,.1])
        m.socket()
    if c=='fairy':
        for s,tag in ((1,'.L'),(-1,'.R')):
            b=m.bone('Wing'+tag,'Chest',s*10,82,8)
            for j,rows in enumerate([[(4,1,32),(15,7,33),(36,10,30),(56,9,24),(74,5,17),(81,2,11)],[(25,1,46),(42,6,42),(61,7,34),(76,6,24),(81,3,13)],[(77,2,14),(82,8,22),(92,6,31),(102,1,37)]]):
                m.sweep(b,[(y,r,1.6,s*x,8+.36*(x-10)+j*2) for y,r,x in rows],12,uvfun=lambda u,y,b,t:(m.front+u,y))
    if c in ('witch','time_mage','wizard','fairy','monk'):
        sign=-1 if c=='witch' else 1
        b='Hand.R' if sign<0 else 'Hand.L'
        x,y,z=hands[sign]
        if c=='monk':
            m.socket('Prayer beads')
            for i in range(18):
                t=2*pi*i/18
                m.oval(b,'wood' if i%3 else 'brass',(x+2.4*sin(t),y-1,z-6+6*cos(t)),(.73,.76,.78),6,4)
            m.limb(b,'gold',(x,y-1,z-12),(x,y-1,z-18),.38,.38)
            m.limb(b,'gold',(x-1.75,y-1,z-14),(x+1.75,y-1,z-14),.38,.38)
        else:
            m.socket('Staff')
            end=85 if c!='fairy' else z+22
            rad=.49 if c=='fairy' else 1.15
            m.tube(b,'wood',[(x,y,z-6 if c=='fairy' else 3),(x,y,z),(x+sign*3,y,end-8),(x+sign*4,y,end)],[rad*.65,rad,rad,rad*1.2],12)
            x+=sign*4
            for i in range(3):
                m.oval(b,'brass',(x,y,end-i*1.7),(rad*1.8,rad*1.8,.64),10,4)
            if c=='fairy':
                for i in range(6):
                    t=i*pi/3
                    m.spike(b,'gold',(x,y,end),(x+4*cos(t),y,end+4*sin(t)),1)
            else:
                m.oval(b,'flame' if c=='time_mage' else 'plum' if c=='wizard' else 'violet',(x,y,end+4),(4.1,4.1,4.1),16,10)
                for i in (-1,1):m.tube(b,'gold',[(x,y,end-1),(x+i*4,y,end+2),(x+i*4.5,y,end+6)],[1,.84,.1])
                m.oval(b,'white',(x-1.5,y-3.45,end+5.65),(.72,.5,.81))
        m.socket()
    if c in ('skeleton','orc','avatar'):
        s=-1
        x,y,z=hands[s]
        b='Hand.R'
        m.socket('Crest shield')
        for i,(rad,mat) in enumerate([(16,'brass'),(14,'blood' if c=='avatar' else 'wood'),(5,'steel'),(3,'gold')]):
            m.oval(b,mat,(x,y-4-i*1.65,z),(rad,2.6,rad),16,6)
        for i in range(10):m.oval(b,'edge',(x+13*cos(i*tau/10),y-8,z+13*sin(i*tau/10)),(.86,.86,.86),6,4)
    if c in ('troll','giant','orc','barbarian'):
        s=-1 if c=='barbarian' else 1
        b='Hand.R' if s<0 else 'Hand.L'
        x,y,z=hands[s]
        m.socket('War maul')
        m.limb(b,'wood',(x,y+7,z-2),(x+s*5,y-19,z+6),1.9,2)
        x+=s*5; y-=18; z+=6
        m.oval(b,'steel' if c=='barbarian' else 'iron',(x,y,z),(10,9,10),10,6)
        for j in range(6):
            a=tau*j/6
            m.spike(b,'edge',(x+7*cos(a),y,z+7*sin(a)),(x+16*cos(a),y,z+16*sin(a)),3.4)
    if c in ('dwarfa','tunneller','imp','horny'):
        m.socket(dict(imp='Pick',horny='Reaper scythe').get(c,'Axe'))
        x,y,z=hands[1];b='Hand.L'
        end=np.array([x+11,y-5,z+28])
        start=np.array([x-13,y+4,z-23])
        if c=='horny':
            end=np.array([x+22,y-10,z+23]);start=np.array([x-51,y-4,z-12])
        if c=='imp':end=np.array([x+3,y-4,z+15]);start=np.array([x-6,y,z-16])
        m.limb(b,'wood',start,end,1.36,1.55)
        if c=='horny':
            m.tube(b,'edge',[end,end+[9,-1,-1],end+[16,-1,-10],end+[18,0,-23],end+[15,1,-33]],[3,4.2,3.7,2.3,.1],8,.34)
        elif c=='imp':
            m.tube(b,'steel',[end+[-13,0,-4],end+[-6,0,0],end,end+[7,0,0],end+[13,0,-4]],[.2,1.5,2.4,1.6,.16])
        else:
            m.oval(b,'steel',end,(12,2.68,7),10,5,-.36)
            m.oval(b,'brass',end,(3,3.4,4),8,5)
    if c in ('skeleton','avatar','thief','samurai','knight'):
        m.socket('Blade')
        x,y,z=hands[1];b='Hand.L'
        vec=np.array(dict(skeleton=(19,-23,-22),avatar=(23,-22,14),knight=(24,-17,42),
                 samurai=(38,-24,24),thief=(10,-9,-18))[c],float)
        a=np.array([x,y,z])
        m.tube(b,'edge',[a+.12*vec,a+.20*vec,a+.85*vec,a+vec],[2.4,3,2,.04],6,.47)
        m.limb(b,'leather',a-.2*vec,a+.15*vec,1.3,1.35)
        g=np.cross(vec,(0,1,0));g=g/np.linalg.norm(g)*7
        m.limb(b,'gold',a+.12*vec-g,a+.12*vec+g,1.3,1.3)
    if c=='archer':
        m.socket('Longbow')
        x,y,z=hands[1];b='Hand.L'
        m.tube(b,'wood',[(x+u*.14,y+v,z+u) for u,v in ((-34,9),(-28,4),(-18,-2),(0,0),(15,-2),(26,4),(32,9))],[.4,1,1.24,1.58,1.24,1,.4])
        m.limb(b,'cream',(x-4.76,y+9,z-34),(x+4.48,y+9,z+32),.26,.26,5)
    if c=='dark_mistress':
        for s,side in ((1,'.L'),(-1,'.R')):
            m.socket('Talon'+side)
            a=np.array(hands[s])
            m.tube('Hand'+side,'edge',[a,a+[s*3,-1,-6],a+[s*5,-3,-15],a+[s*4,-7,-22],a+[s,-10,-26]],[2.3,3.1,2.44,1.7,.12],8,.57)
    m.socket()
