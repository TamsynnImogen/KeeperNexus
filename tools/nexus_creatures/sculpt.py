"""Build articulated lofts and sockets in sprite sheet coordinates (Z up, facing -Y)."""
import json
import math
from math import pi, cos, sin, tau

import numpy as np
from PIL import Image

from roster import BUILD, PACK, MODELS

# Pigment ramps. Names are local to the modelling recipes, all surfaces share one atlas.
PIGMENTS = dict(ink='20171b', shadow='372027', pupil='0e0b12', white='ffefc2', eye='ffd65c',
    ruby='fa3621', brass='b27a30', gold='ffca57', steel='8e8d86', edge='dbd3ad', iron='49444a',
    ebony='292633', leather='603422', strap='915333', wood='71402a', bone='d6b47e', tooth='fff0c5',
    blood='9b2521', red='ca3923', rust='88381e', orange='e56b20', peach='d38a54', tan='955338',
    mud='72422a', olive='706f32', moss='485022', lime='9f9e45', cloth='58363a', dark='32352a',
    cream='debe83', pink='a44359', grape='793356', violet='78638f', lilac='be9ebd', plum='501d39',
    green='476438', leaf='838448', amber='ef992c', copper='a55632', chitin='382c29', honey='c1924c',
    silk='f9d9ae', shell='564532', slate='55506a', grey='a19689', smoke='6c5841', frost='d3e2d7',
    spirit='a1b6a1', flame='ffb016', ember='f64711', azure='5bbbce', aqua='96eee6', sinew='75342b',
    coal='211a17', hair='472820', auburn='9c4923', blond='efb733', jade='55713a', cream2='f4de95',
    mail='989282', scales='707032', velvet='8b2945', wing='dba772', hide='b16739')
COLS = list(PIGMENTS)
assert len(COLS) <= 64


def texture(code, ref):
    rng = np.random.default_rng(list(MODELS).index(code)+100)
    table = np.array(ref['palette'],float)
    light = np.array([.299,.587,.114])
    atlas = np.zeros((1024,1024,3),np.uint8)
    y,x = np.mgrid[0:128,0:128].astype(float)/127
    for k,(name,rgb) in enumerate(PIGMENTS.items()):
        base=np.array(list(bytes.fromhex(rgb)),float)
        lum=base@light
        target=table*(lum/np.maximum(20,table@light))[:,None]
        closest=target[np.argmin(((target-base)**2).sum(1))]
        base=base*.83+closest*.17
        fleck=rng.normal(0,.022,x.shape)
        grain=np.sin(32*x+5*np.sin(11*y)+3*np.sin(23*y))*.018+np.sin(65*x+7*y)*.015
        soft=np.sin(pi*y)**.5
        tone=.64+.40*soft+.13*(.5-y)+grain+fleck
        if name in ('steel','edge','iron','gold','brass','copper','ebony','mail','shell','chitin'):
            tone+=.18*np.cos(tau*x*3)+.25*np.exp(-((y-.26-.05*np.cos(19*x))/.042)**2)
            tone+=.34*(np.exp(-((y-.08)/.012)**2)+np.exp(-((y-.92)/.012)**2))
        if name in ('mail','scales','hide','leather'):
            rows=14 if name=='mail' else 8
            u=x*(rows*2)+.5*(np.floor(y*rows)%2)
            v=y*rows%1
            seam=v-.68+.39*(2*(u%1)-1)**2
            tone+=(-.32*np.exp(-(seam/.09)**2)+.23*np.exp(-((seam+.15)/.09)**2))*(.4 if name in ('hide','leather') else 1)
        if name in ('wood','strap','hair','blond','auburn','bone','wing','leaf'):
            tone+=.08*np.sin(84*x+3*np.sin(9*y))+.05*np.cos(130*x+2*np.sin(8*y))
        if name in ('eye','ruby','flame','aqua','white'):tone=.72+soft*.46
        ix,iy=k%8*128,k//8*128
        atlas[iy:iy+128,ix:ix+128]=np.clip(tone[...,None]*base,0,255)
    (PACK/'Textures').mkdir(exist_ok=True,parents=True)
    return Image.fromarray(atlas)


def unit(v):
    return v/max(np.linalg.norm(v),1e-9)


class Sculpt:
    def __init__(self,code):
        self.code=code
        self.ref=json.loads((PACK/'References/measurements.json').read_text())[code]
        self.bones={}
        self.parts={}
        self.part='Body'
        self.kind='human'
        self.meta={}
        self.joint('Root',None,(0,0,0))

    def joint(self,name,parent,point):
        assert parent in self.bones or parent is None
        self.bones[name]=(parent,list(point))
        return name

    def socket(self,name='Body'):
        self.part=name

    def rings(self,bone,colour,rings,closed=True):
        assert bone in self.bones
        part=self.parts.setdefault(self.part,dict(vertices=[],faces=[],uv=[],groups={}))
        if self.part!='Body' and part['groups']:
            assert bone in part['groups'], (self.part,bone)
        verts=part['vertices']
        uv=part['uv']
        faces=part['faces']
        n=len(rings[0])
        idx=len(verts)
        tile=COLS.index(colour)
        def coord(u,v):
            return ((tile%8+.035+.93*u)/8,.125-(tile//8+.84-.68*v)/64)
        for j,ring in enumerate(rings):
            for i,pt in enumerate(ring):
                verts.append(list(pt))
                if j:
                    a=idx+(j-1)*n+i
                    b=idx+(j-1)*n+(i+1)%n
                    faces.append([a,b,b+n,a+n])
                    v0,v1=(j-1)/(len(rings)-1),j/(len(rings)-1)
                    uv.extend([coord(i/n,v0),coord((i+1)/n,v0),coord((i+1)/n,v1),coord(i/n,v1)])
        if closed:
            for j,order in [(idx,list(reversed(range(n)))),(len(verts)-n,list(range(n)))]:
                faces.append([j+i for i in order])
                uv.extend([coord(.5+.44*cos(i*tau/n),.5+.44*sin(i*tau/n)) for i in order])
        part['groups'].setdefault(bone,[]).extend(range(idx,len(verts)))

    def loft(self,bone,colour,profile,n=12,flute=0):
        # Each section is (height, half width, half depth, optional Y, optional X).
        rings=[]
        for z,w,d,*offset in profile:
            y,x=(offset+[0,0])[:2]
            rings.append([(x+w*cos(t)*(1+flute*cos(t*n/2)),y+d*sin(t)*(1+flute*cos(t*n/2)),z)
                          for t in np.arange(n)*tau/n])
        self.rings(bone,colour,rings)

    def oval(self,bone,colour,p,r,n=10,m=6,tilt=0):
        x,y,z=p
        w,d,h=r
        rings=[]
        for a in np.linspace(-1.49,1.49,m+1):
            ring=[]
            for t in np.arange(n)*tau/n:
                xx=w*cos(a)*cos(t)
                zz=h*sin(a)
                ring.append((x+xx*cos(tilt)-zz*sin(tilt),y+d*cos(a)*sin(t),z+xx*sin(tilt)+zz*cos(tilt)))
            rings.append(ring)
        self.rings(bone,colour,rings)

    def tube(self,bone,colour,points,radii,n=8,flat=1):
        path=np.array(points,dtype=float)
        rings=[]
        ax=None
        for i,p in enumerate(path):
            direction=unit(path[min(i+1,len(path)-1)]-path[max(i-1,0)])
            if ax is None:
                ax=np.eye(3)[np.argmin(abs(direction))]
            ax=unit(ax-direction*(ax@direction))
            ay=np.cross(direction,ax)
            rings.append([p+radii[i]*(cos(t)*ax+flat*sin(t)*ay) for t in np.arange(n)*tau/n])
        self.rings(bone,colour,rings)

    def limb(self,b,c,p,q,r,s,n=10):
        a,bp=np.array(p),np.array(q)
        self.tube(b,c,[a,.73*a+.27*bp,.25*a+.75*bp,bp],[r*.86,r,s*1.07,s*.84],n)

    def spike(self,b,c,p,q,r,n=7):
        self.tube(b,c,[p,q],[r,.055*r],n)

    def save(self):
        self.bake(texture(self.code,self.ref))
        payload=dict(bones=self.bones,parts=self.parts,kind=self.kind,meta=self.meta,
                     heights=self.ref['heights'])
        count=sum(len(f)-2 for part in self.parts.values() for f in part['faces'])
        print(self.code,count,list(self.parts),flush=True)
        (BUILD/'sculpts').mkdir(exist_ok=True,parents=True)
        (BUILD/'sculpts'/f'{self.code}.json').write_text(json.dumps(payload,separators=(',',':')))
