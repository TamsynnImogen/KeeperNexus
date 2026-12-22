"""Local joint choreography. Pitch, roll and yaw are in degrees about world-aligned rest axes."""
from math import sin,cos,pi,tau,exp

CLIPS={'Idle':60,'Walk':30,'Run':20,'Drag':32,'Attack':28,'RangedAttack':32,'CastSpell':36,
       'Custom':34,'Dig':24,'Smoke':66,'Relax':65,'PrettyDance':40,'Hit':14,'GotSlapped':18,
       'Grab':36,'Celebrate':42,'Sleep':72,'Eat':34,'Torture':32,'Scream':40,'Die':44,
       'Dying':42,'Corpse':2,'Roar':38,'Piss':55,'Angry':43}
ONCE={'Attack','RangedAttack','CastSpell','Hit','GotSlapped','Die','Roar','Custom'}


def smooth(t):
    t=max(0,min(1,t))
    return t*t*(3-2*t)


def move(code,data,name,t):
    angles={}
    kind=data['kind']
    meta=data['meta']
    walk=name in ('Walk','Run','Drag')
    run=name=='Run'
    side=1 if code not in ('barbarian','witch') else -1
    air=kind in ('flyer','spirit') or code=='fairy'
    insect=kind=='insect'
    big=meta.get('heavy',False)
    robe=meta.get('robe',False)
    a=2*pi*t
    s=sin(a)
    c=cos(a)
    wave=sin(2*a)
    u=.5-.5*c
    x=y=z=0
    def put(j,rx=0,ry=0,rz=0):
        angles[j]=(rx,ry,rz)
    if air:
        z=3*s+1
    if name=='Idle':
        put('Chest',2.6*s,0,1.5*c)
        put('Head',-2*s,0,7*c)
        put('Root',.9*s,0,1.6*s)
        z+=.59*wave
    if walk:
        speed=1.4 if run else 1
        if name=='Drag':s=-s
        step=s*speed*(.46 if robe else .74 if big else 1)
        put('Pelvis',5 if run else 0,2*c,5*s)
        put('Spine',7 if run else 2,0,-6*s)
        put('Chest',3 if run else 0,0,-5*s)
        put('Head',-5 if run else -2,0,2*s)
        for sign,sd in ((1,'.L'),(-1,'.R')):
            k=max(0,sign*c)
            put('Thigh'+sd,-28*step*sign-5)
            put('Shin'+sd,4+34*k*speed)
            put('Foot'+sd,11*step*sign-14*k)
            put('Arm'+sd,(42 if name=='Drag' else 17*step*sign),-sign*(5 if run else 0))
            put('Fore'+sd,-8-10*k)
        h=data['heights']
        j=t*len(h)
        bob=(h[int(j)%len(h)]*(1-j%1)+h[(int(j)+1)%len(h)]*(j%1)-sum(h)/len(h))
        z+=min(3,max(-3,bob*.38))+(2.6 if run else 1.1)*abs(s)
        if kind!='human':put('Root',4*s if air else 2*wave,3*s,3*c)
    if name in ('Attack','Dig'):
        wind=smooth(t/.35)*(1-smooth((t-.38)/.22))
        strike=smooth((t-.4)/.20)*(1-smooth((t-.69)/.31))
        if name=='Dig':wind*=.66
        put('Chest',-12*wind+20*strike,0,side*(19*wind-26*strike))
        put('Head',5*wind-8*strike,0,-side*(10*wind-12*strike))
        put('Spine',-3*wind+9*strike)
        for sign,sd in ((1,'.L'),(-1,'.R')):
            force=1 if sign==side or name=='Dig' else .3
            put('Arm'+sd,(-88*wind-38*strike)*force,-sign*12*wind,sign*14*wind)
            put('Fore'+sd,-38*wind*force-9*strike)
        if kind!='human':
            put('Root',-11*wind+12*strike)
            put('Head',-12*wind+21*strike)
            put('Jaw',29*wind-5*strike)
        y=-7*strike
        z+=3*wind-3*strike
    if name in ('RangedAttack','CastSpell','Custom'):
        reach=smooth(t/.43)*(1-smooth((t-.68)/.32))
        thrust=exp(-((t-.61)/.095)**2)*u
        cast=name=='CastSpell'
        put('Root',-5*reach+7*thrust,0,(13 if name=='Custom' else 3)*s)
        put('Spine',-7*reach+10*thrust)
        put('Chest',-11*reach+15*thrust,0,(21 if name!='Custom' else -27)*reach)
        put('Head',-14*reach+15*thrust,0,-13*reach)
        for sign,sd in ((1,'.L'),(-1,'.R')):
            power=1 if cast or sign==side else .51
            put('Arm'+sd,(-112 if cast else -74)*reach*power+23*thrust,-sign*26*reach,-sign*14*thrust)
            put('Fore'+sd,-35*reach+29*thrust)
        if code=='archer' and name=='RangedAttack':
            put('Arm.L',-48*reach,0,-24*reach)
            put('Arm.R',-26*reach,0,18*reach)
            put('Fore.R',-58*reach+41*thrust,0,-33*reach)
        put('Jaw',35*reach)
        z+=5*reach
    if name in ('Hit','GotSlapped'):
        k=smooth(t/.16)*(1-smooth((t-.16)/.84))
        flip=1 if name=='Hit' else -1
        put('Root',-9*k,8*flip*k,11*flip*k)
        put('Spine',-14*k,8*flip*k)
        put('Head',-22*k,0,flip*24*k)
        put('Arm.L',-25*k,-15*k)
        put('Arm.R',-28*k,15*k)
        y=6*k
    if name in ('Die','Corpse','Dying','Sleep','Relax'):
        f=smooth((t-.12)/.69) if name=='Die' else 1
        sleeping=name=='Sleep'
        rest=name=='Relax'
        twitch=sin(3*a) if name=='Dying' else 0
        z=0
        if kind=='human':
            put('Root',(-84 if not sleeping else -8)*f if not rest else -10,81*f if sleeping else 0,0)
            put('Chest',(13 if sleeping else 4)*f+2*s*(sleeping or rest)+4*twitch)
            put('Head',14*f+3*twitch,0,16*f)
            for sign,sd in ((1,'.L'),(-1,'.R')):
                put('Arm'+sd,(-16 if sleeping else 4)*f,-sign*(12 if sleeping else 30)*f)
                put('Fore'+sd,(-43 if sleeping else -9)*f+5*twitch)
                put('Thigh'+sd,(-80 if rest else -45 if sleeping else -13)*f)
                put('Shin'+sd,(68 if sleeping else 22)*f)
            if rest:z=-.55*meta.get('p',40)
        else:
            put('Root',5+2*s if sleeping or rest else 0,(0 if sleeping or rest else (174 if insect else 79))*f+6*twitch)
            put('Head',18*f+6*twitch+4*s*(sleeping or rest))
            put('Chest',6*f+2*s*(sleeping or rest))
            if sleeping or rest:put('Root',6+2*s,2*s,6*c if rest else 0)
        if name=='Die':z=5*sin(pi*t)
    if name in ('Eat','Smoke','Piss'):
        bite=.5+.5*sin(a*(2 if name=='Eat' else 1))
        put('Chest',6*bite if name=='Eat' else -5*bite)
        put('Head',13*wave if name=='Eat' else 8*c,0,-10*bite)
        put('Arm.R',-43-16*bite,8,14)
        put('Fore.R',-80-12*bite)
        put('Jaw',20*bite)
        put('Root',4*wave,0,3*s)
        if name=='Piss':
            put('Arm.R',-8,17)
            put('Fore.R',-12)
            put('Thigh.L',-6,-13)
            put('Root',-4,3*s,-12*u)
    if name in ('Celebrate','PrettyDance','Roar','Angry'):
        dance=name=='PrettyDance'
        angry=name=='Angry'
        roar=name=='Roar'
        k=u if roar else 1
        for sign,sd in ((1,'.L'),(-1,'.R')):
            put('Arm'+sd,(-46 if angry else -83 if dance else -109+25*wave*sign)*k,-sign*28*k)
            put('Fore'+sd,(-66+8*sin(a*6) if angry else -41+28*sign*s)*k)
            put('Thigh'+sd,-26*max(0,sign*wave)*k)
            put('Shin'+sd,33*max(0,sign*wave)*k)
        put('Chest',(-15 if roar else 9 if angry else 5*wave)*k,0,11*s*k)
        put('Head',(-23+5*sin(6*a))*k,0,10*wave*k)
        put('Jaw',30*k)
        put('Root',(-12 if roar else 4*s)*k,6*wave*k,(35 if dance else 7)*s*k)
        z+=(3 if angry else 8)*abs(wave)*k
    if name in ('Scream','Torture','Grab'):
        hanging=name=='Grab'
        force=1 if name=='Torture' else .56
        put('Root',8+11*wave*force,11*s*force,9*sin(3*a))
        put('Head',-22+16*sin(4*a),0,18*s)
        put('Chest',8*wave,0,11*c)
        put('Jaw',32+4*wave)
        for sign,sd in ((1,'.L'),(-1,'.R')):
            put('Arm'+sd,-24 if hanging else -107,-sign*(30+19*wave))
            put('Fore'+sd,-38+22*s*sign)
            put('Thigh'+sd,sign*24*wave-13)
            put('Shin'+sd,24+21*sign*s)
        z+=3*(s if hanging else wave)
    if 'SecondHead' in data['bones']:
        rx,ry,rz=angles.get('Head',(0,0,0))
        put('SecondHead',rx*.86+4*wave,ry,-rz-6*s)
    quiet=name in ('Sleep','Corpse','Die','Dying','Relax')
    for side,sign in (('.L',1),('.R',-1)):
        if 'Wing'+side in data['bones']:
            put('Wing'+side,0,sign*(-21 if quiet else (43 if air else 16)*sin((5 if air else 2)*a)),0)
        for i in range(4):
            j=f'Leg{i}'+side
            if j not in data['bones']:continue
            lift=max(0,sign*(-1)**i*c)
            swing=sign*(-1)**i*s
            if quiet:
                f=smooth(t) if name=='Die' else 1
                put(j,0,sign*19*f)
                put('Knee'+j,0,-sign*28*f)
            elif walk:
                put(j,-22*swing if kind=='quad' else 0,-sign*13*lift,19*swing if insect else 0)
                put('Knee'+j,22*lift if kind=='quad' else 0,sign*19*lift)
            else:
                put(j,4*s,sign*(4 if name=='Idle' else 14)*wave)
    for i in range(6):
        if name in ('Die','Corpse'):
            put('Tail'+str(i),0,0,4)
        else:
            put('Tail'+str(i),3*sin(a-.6*i),0,(10 if walk else 6)*sin(a-.64*i))
        if kind=='tendril':
            bend={'Attack':-26,'Dig':-19,'RangedAttack':-15,'CastSpell':-9}.get(name,0)
            put('Link'+str(i),4*sin(a-.67*i)+bend*wave,4*sin(a-.51*i),6*c)
            if quiet:
                put('Link'+str(i),12+2*s if name in ('Sleep','Relax') else 15*(smooth(t) if name=='Die' else 1),0,2)
    return angles,(x,y,z)
