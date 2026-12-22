"""Landmarks measured in 500-unit concept sheet space. X relative to centreline."""
from math import cos, sin, pi
from plate import Plate

# front/rear, crown chin shoulder belt crotch knee boot sole, head radius,
# chest waist, shoulder centre/radius, elbow x/r, fist x/r, upper leg x/r, ankle x/r, neck offset
PEOPLE={
'druid':(54,234,55,91,80,135,163,174,195,216,14,27,24,25,11,27,9,27,8,15,11,19,8,12),
'imp':(59,272,39,86,76,99,112,132,143,160,17,22,16,25,8,34,5,36,8,12,7,15,5,22),
'horny':(64,282,34,61,70,108,136,172,205,249,9,19,13,28,12,31,6,27,7,11,9,19,9,6),
'troll':(62,295,12,46,38,87,104,121,135,151,19,24,22,28,10,42,6,42,9,18,8,23,6,19),
'vampire':(59,233,14,44,57,109,134,176,241,264,10,22,17,24,9,27,9,25,6,10,8,19,7,4),
'skeleton':(55,219,24,55,63,114,120,166,207,236,10,15,5,19,4,29,3,32,4,12,4,17,3,5),
'dark_mistress':(63,237,24,49,61,94,113,157,187,250,8,15,9,20,6,31,5,42,4,10,9,23,5,2),
'witch':(65,221,18,48,57,95,121,157,181,237,14,15,12,21,6,30,5,40,5,11,9,21,5,2),
'wizard':(54,228,58,96,88,117,150,190,208,233,13,21,18,23,8,30,9,33,6,12,8,21,6,5),
'fairy':(56,241,41,64,78,104,130,167,195,249,8,11,8,15,4,22,3,28,4,7,6,4,3,2),
'monk':(54,254,35,70,65,113,145,190,232,251,16,26,22,25,9,33,10,35,6,13,9,23,6,10),
'time_mage':(53,236,94,130,110,134,159,183,207,225,13,22,17,22,8,30,8,29,6,11,7,18,6,6),
'sorceror':(55,231,19,61,57,104,138,193,244,262,14,21,17,22,8,31,8,24,6,12,7,20,7,4),
'archer':(52,203,13,44,58,94,124,166,190,249,11,20,15,24,6,29,4,31,5,11,10,17,6,2),
'avatar':(53,207,23,53,64,102,143,174,191,237,11,20,17,27,9,34,6,37,6,13,9,22,6,2),
'knight':(58,239,64,95,104,136,159,190,206,248,11,21,17,25,10,32,7,29,7,13,10,21,7,3),
'dwarfa':(65,282,20,62,67,91,112,124,135,148,19,29,27,32,13,38,10,40,9,17,14,21,10,7),
'tunneller':(66,292,9,54,58,82,127,136,143,156,19,28,26,32,12,37,12,38,9,19,14,24,10,8),
'thief':(60,241,10,42,59,91,120,165,185,252,12,21,15,25,7,31,6,38,5,12,10,20,7,2),
'giant':(62,289,22,51,68,110,136,181,192,253,11,27,22,31,13,43,9,47,10,16,13,24,11,5),
'barbarian':(69,246,51,76,91,123,152,179,190,242,9,25,18,27,10,37,7,38,7,12,10,22,11,3),
'samurai':(63,228,41,68,80,115,137,181,225,249,9,22,16,27,7,31,5,34,5,12,9,19,6,1),
'orc':(69,295,45,85,92,150,172,200,219,256,18,26,23,26,9,37,6,41,7,15,8,18,5,12)
}
ROBES={'wizard':38,'vampire':41,'monk':43,'sorceror':42,'time_mage':37,'samurai':36}
PLATE={'avatar','knight','horny','dark_mistress','samurai','thief','archer','witch','dwarfa','tunneller','druid'}

def person(c):
    front,rear,top,chin,sh,belt,crotch,knee,boot,sole,r,w,a,s,sr,e,er,hand,hr,l,lr,f,fr,lean=PEOPLE[c]
    m=Plate(c,front,rear,top,sole,max(325,rear+hand+hr+6),min(280,sole+8))
    robe=c in ROBES
    m.meta=dict(robe=robe,heavy=w>23,p=(sole-crotch+lr)*m.k)
    hip=crotch-lr
    mid=(sh+belt)/2
    m.bone('Pelvis','Root',0,hip)
    m.bone('Spine','Pelvis',0,belt)
    m.bone('Chest','Spine',0,mid,-lean*.22)
    m.bone('Head','Chest',0,chin-3,-lean)
    depth=.76*w
    neck=sh-.64*sr
    torso=[(neck-2,r*.8,r*.8,0,-lean*.63),(sh,w*.94,depth*.91,0,-lean*.43),
           (sh+(belt-sh)*.24,w,depth,0,-lean*.34),(mid,w*.91,depth*.94,0,-lean*.25),
           (belt-4,a,a*.78),(belt+2,a*1.03,a*.8),(crotch-2,max(a,l+lr)*.92,a*.77),(crotch,max(lr,l),lr*.86)]
    if c in ('orc','troll'):
        torso[3:5]=[(mid,w,depth,0,-lean*.4),(belt-14,w*1.06,w*.98,0,-lean*.5),(belt-3,a,a*.87)]
    if c=='skeleton':
        torso=[(59,7,6),(66,16,10),(77,16,11),(89,13,9),(95,5,4),(105,4,4),(111,14,7),(118,11,6)]
    def byrow(u,y,back,t):
        if c in ('vampire','knight','tunneller') and not back and (mid-7<y<belt-3 or (c=='tunneller' and 87<y<104)):
            return rear-u,y
        return (rear-u if back else front+u,y)
    m.sweep('Chest',torso,n=28,chain=[('Spine',mid,8),('Pelvis',belt,6)],uvfun=byrow)
    if chin<sh:
        m.sweep('Head',[(chin-r*.56,r*.59,r*.68,0,-lean),(chin,r*.6,r*.62,0,-lean),(sh+4,r*.85,r*.84,0,-lean*.39)],12)
    h=chin-top
    helmet=c in ('avatar','knight','dark_mistress')
    m.patch('Head',[(top,r*(.71 if helmet else .22),r*.35,0,-lean*.8),
        (top+.09*h,r*(.95 if helmet else .65),r*.72,0,-lean*.86),
        (top+.26*h,r*.97,r,0,-lean),(top+.45*h,r,r*1.06,0,-lean),
        (top+.58*h,r*.92,r*.98,0,-lean-1),(top+.73*h,r*.89,r*.88,0,-lean-2),
        (top+.89*h,r*.74,r*.74,0,-lean-2.6),(chin,r*.4,r*.49,0,-lean-3)],
        'Helm' if helmet or c=='druid' else None,n=28,face=True,step=1.9)
    if robe:
        end=sole-(14 if c in ('monk','samurai') else 5 if c=='wizard' else 2)
        width=ROBES[c]
        m.sweep('Pelvis',[(belt,a,a*.81),(belt+7,a+2,a*.94),(crotch,a*1.26,a*1.05),
               (knee,width*.79,width*.63,0,2),(end-5,width*.95,width*.75,0,4),(end,width,width*.78,0,5)],
               n=36,step=5,fold=.07)
    if c not in ('skeleton','imp','fairy','dark_mistress') and not robe:
        m.patch('Pelvis',[(belt-5,a*1.03,a*.81),(belt-4,a*1.08,a*.87),(belt+4,a*1.09,a*.88),(belt+5,a*1.04,a*.83)],'Belt',n=24)
    if c in ('archer','avatar','thief','knight','tunneller','dwarfa','samurai','druid','orc','barbarian','giant'):
        end={'druid':184,'orc':191,'giant':163,'avatar':159,'barbarian':173}.get(c,crotch+4)
        width={'druid':7,'orc':9,'giant':13,'barbarian':11}.get(c,1.49*a)
        m.sweep('Pelvis',[(belt+3,a,a*.88),(belt+10,a*1.17,a*.95),(crotch,width*1.07,a*1.02),(end,width,a*.96)],n=24,fold=.046)
    hands={}
    for sign,tag in ((1,'.L'),(-1,'.R')):
        arm,fore,palm=[''.join((k,tag)) for k in ('Arm','Fore','Hand')]
        el=sh+(belt-sh)*.85
        finish={'druid':128,'imp':149,'troll':123,'tunneller':109,'dwarfa':112,'monk':134,
                'wizard':152,'vampire':101,'sorceror':100,'time_mage':154,'fairy':151}.get(c,crotch+10)
        wrist=finish-hr*1.7
        el=min(wrist-6,el)
        reach=hr*1.2+lean*.55
        m.bone(arm,'Chest',sign*s,sh,-lean*.36)
        m.bone(fore,arm,sign*e,el)
        m.bone(palm,fore,sign*hand,wrist,-reach)
        hands[sign]=m.pos(sign*hand,finish-hr,-reach)
        def armuv(u,y,back,t):
            mirror=c in ('knight','vampire') or (c=='druid' and y>129)
            if c in ('samurai','dwarfa','barbarian','skeleton','orc','troll','tunneller','archer','imp','witch'):
                u=abs(u)*(-1 if c in ('troll','witch','imp') else 1)
            return (rear-u if back or mirror else front+u,y)
        cuff=er*(1.9 if robe and c!='samurai' else 1.1)
        m.sweep(arm,[(sh-sr*.69,sr*.44,sr*.5,sign*s,-lean*.36),
            (sh,sr*.94,sr,sign*s,-lean*.36),
            ((el+sh)*.5,sr*.87,sr*.94,sign*(s+e)/2),
            (el-1,er*.89,er,sign*e),(el+2,er,er*1.11,sign*e,-reach*.18),
            ((wrist+el)*.5,cuff,cuff*1.08,sign*(hand+e)/2,-reach*.56),
            (wrist,cuff*(1.08 if robe else .71),cuff*.88,sign*hand,-reach),
            (finish-hr,hr,hr,sign*hand,-reach-1),(finish-.8,hr*.68,hr*.7,sign*hand,-reach-2),
            (finish,hr*.37,hr*.38,sign*hand,-reach-2)],16,chain=[(fore,el,5),(palm,wrist,3)],uvfun=armuv)
        if c in PLATE:
            broad=c in ('archer','samurai','thief')
            m.patch(arm,[(sh-sr*1.28,sr*.38,sr*.5,sign*s,-lean*.36),
              (sh-sr*.85,sr*(1.83 if broad else 1),sr,sign*s,-lean*.36),
              (sh,sr*1.16,sr*1.28,sign*s,-lean*.36),(sh+sr*.7,sr*1.12,sr*1.25,sign*s,-lean*.36)],
              'Mantle'+tag,n=16,uvfun=armuv)
        thigh,shin,foot=[k+tag for k in ('Thigh','Shin','Foot')]
        ankle=sole-max(3,min(fr*1.52,(sole-boot)*.65))
        kx=(l+f)*.5
        m.bone(thigh,'Pelvis',sign*l,hip)
        m.bone(shin,thigh,sign*kx,knee,-4)
        m.bone(foot,shin,sign*f,ankle)
        def leguv(u,y,back,t):
            if c in ('troll','imp','orc','druid','dwarfa','tunneller'):u=-abs(u)
            return (rear-u if back else front+u,y)
        rows=[(hip-1,lr*.71,lr*.9,sign*l),(crotch+1,lr,lr*1.19,sign*l),
           ((knee+crotch)*.5,lr*.93,lr*1.08,sign*(l+kx)/2,-2),(knee-2,lr*.73,lr*.81,sign*kx,-4),
           (knee,lr*.77,lr*.85,sign*kx,-4),(knee+2,lr*.68,lr*.76,sign*kx,-3),
           (boot,fr*1.22,fr*1.36,sign*(kx+f)/2,1),((ankle+boot)*.5,fr*1.07,fr*1.22,sign*f,1),
           (ankle,fr*.88,fr*.9,sign*f),(ankle+1,fr,fr*1.37,sign*f,-fr*.27),
           (sole-1.6,fr*1.26,fr*1.91,sign*(f+fr*.31),-fr*.86),(sole,fr*1.24,fr*1.92,sign*(f+fr*.31),-fr*.88)]
        rows=sorted({r[0]:r for r in rows}.values())
        m.sweep(thigh,rows,16,step=4 if robe else 3,chain=[(shin,knee,5),(foot,ankle,3)],uvfun=leguv)
    from gear import dress
    dress(m,c,hands,sh,top,lean,r,w,sole)
    return m
