"""Sweep hand-marked cross sections in the coordinate space of the concept plates.
Each section has separate front and back UVs. Blending zones follow the joint chain.
"""
from math import sin, cos, tau, pi, exp
import numpy as np
from PIL import Image,ImageDraw,ImageFilter
from roster import PACK
from sculpt import Sculpt

class Plate(Sculpt):
    def __init__(self,code,front,rear,top,ground,extent=330,limit=270):
        super().__init__(code)
        self.front,self.rear=front,rear
        self.base=ground
        self.k=100/(ground-top)
        self.extent,self.limit=extent,limit

    def pos(self,x,y,d=0):
        return (x*self.k,d*self.k,(self.base-y)*self.k)

    def bone(self,name,parent,x,y,d=0):
        return self.joint(name,parent,self.pos(x,y,d))

    def uv(self,x,v):
        return (max(.001,min(.999,x/self.extent)),1-max(.001,min(.873,v/self.limit*.875)))

    def sweep(self,b,profile,n=20,step=3,fold=0,face=False,uvfun=None,chain=(),curve=None):
        # top down: row, radius X, radius Y, centre X, centre depth
        rows=np.array([list(q)+[0]*(5-len(q)) for q in profile],float)
        assert (np.diff(rows[:,0])>0).all(),(self.code,b,rows)
        rings=[];coords=[];weights=[]
        for hi,lo in zip(rows,rows[1:]):
            for row in np.linspace(hi,lo,max(1,int(np.ceil((lo[0]-hi[0])/step))),endpoint=False):
                rings.append(row)
        rings.append(rows[-1])
        pts=[]
        for y,r,d,x,h in rings[::-1]:
            ring=[]
            distrib={b:1}
            for joint,level,width in chain:
                q=max(0,min(1,.5+(y-level)/(2*width)))
                distrib={j:w*(1-q) for j,w in distrib.items() if w*(1-q)>.00001}
                if q>0:distrib[joint]=q
            for i in range(n):
                t=i*tau/n
                f=1+fold*cos(t*(n//3)+.018*y)
                xx=x+r*cos(t)*f
                depth=h+d*sin(t)*f
                if face and sin(t)<0:
                    row=(y-rows[0,0])/(rows[-1,0]-rows[0,0])
                    depth-=d*(.35*exp(-((row-.62)/.136)**2-28*cos(t)**2)+.08*exp(-((row-.42)/.08)**2)*sin(t)**2)
                if curve:xx,y2,depth=curve(xx,y,depth,t)
                else:y2=y
                ring.append(self.pos(xx,y2,depth))
                u=x+.965*r*cos(t)
                coords.append([self.uv(*(uvfun(u,y,back,t) if uvfun else
                                  (self.rear-u if back else self.front+u,y))) for back in (0,1)])
                weights.append(distrib)
            pts.append(ring)
        part=self.parts.get(self.part,{'vertices':[]})
        off=len(part['vertices'])
        start=len(part.get('faces',[]))
        self.rings(b,'ink',pts)
        part=self.parts[self.part]
        index=len(part['uv'])-sum(map(len,part['faces'][start:]))
        for j,poly in enumerate(part['faces'][start:]):
            back=(j%n)<n//2 if len(poly)==4 else False
            for vert in poly:
                part['uv'][index]=coords[vert-off][int(back)]
                index+=1
        if chain:
            del part['groups'][b][-len(coords):]
            for j,dist in enumerate(weights):
                for bone,w in dist.items():
                    part.setdefault('weights',{}).setdefault(bone,{}).setdefault(str(round(w,5)),[]).append(j+off)

    def patch(self,b,profile,name=None,**options):
        if name:self.socket(name)
        self.sweep(b,profile,**options)
        self.socket()

    def path(self,b,col,points,radii,n=9,flat=1):
        self.tube(b,col,[self.pos(*p) for p in points],np.array(radii)*self.k,n,flat)

    def bake(self,palette):
        src=Image.open(PACK/'Concept Art'/f'{self.code}.png').convert('RGB')
        scale=src.width/500
        canvas=Image.new('RGB',(1024,1024),(41,34,32))
        crop=src.crop((0,0,round(scale*self.extent),round(scale*self.limit)))
        canvas.paste(crop.resize((1024,896),Image.Resampling.LANCZOS))
        # Extrapolate paint beyond the silhouette on slate so joint seams have padding.
        pixels=np.asarray(canvas,dtype=np.int16)
        red,green,blue=pixels.transpose(2,0,1)
        clear=(blue>=red+2)&(red<73)&(blue<88)&(green<=red+10)&(blue<red+21)
        if self.code not in ('floating_spirit','ghost'):
            known=(~clear).astype('uint8')*255
            for radius in (2,5,11,22,38):
                a=Image.fromarray(known).filter(ImageFilter.BoxBlur(radius))
                col=Image.fromarray(np.where(known[:,:,None]>0,np.asarray(canvas),0).astype('uint8'))
                smooth=np.asarray(col.filter(ImageFilter.BoxBlur(radius)),dtype='f')
                den=np.asarray(a)
                fill=np.clip((smooth*255)/np.maximum(den[:,:,None],1),0,255).astype('uint8')
                use=(known==0)&(den>24)
                canvas.paste(Image.fromarray(fill),mask=Image.fromarray(use))
                known[use]=255
        mask=Image.new('L',(1024,1024))
        draw=ImageDraw.Draw(mask)
        for part in self.parts.values():
            i=0
            for f in part['faces']:
                uv=part['uv'][i:i+len(f)]
                if min(y for x,y in uv)>.125:
                    draw.polygon([(x*1024,(1-y)*1024) for x,y in uv],fill=255)
                i+=len(f)
        mask=mask.filter(ImageFilter.MaxFilter(9))
        canvas=Image.composite(canvas,Image.new('RGB',canvas.size,(46,34,31)),mask)
        canvas.paste(palette.resize((1024,128),Image.Resampling.LANCZOS),(0,896))
        # Fine relief and a packed roughness / metallic estimate from local variation.
        rgb=np.asarray(canvas,dtype=np.float32)
        lum=rgb@np.array([.299,.587,.114],np.float32)
        blur=np.asarray(canvas.convert('L').filter(ImageFilter.GaussianBlur(2)),dtype=np.float32)
        dy,dx=np.gradient((lum-blur*.75)*.006)
        n=np.stack((-dx,dy,np.ones_like(dx)),axis=-1)
        n/=np.linalg.norm(n,axis=2,keepdims=True)
        gloss=np.clip((lum-55)/145,0,1)
        metal=np.clip(1-np.ptp(rgb,axis=2)/60,0,1)*gloss*.68
        orm=np.stack((np.ones_like(dx),.78-.38*gloss,metal),axis=2)
        for suffix,v in [('colour',rgb*1.09+3),('normal',(n+1)*127.5),('orm',orm*255)]:
            Image.fromarray(np.clip(v,0,255).astype(np.uint8)).save(PACK/'Textures'/f'{self.code}_{suffix}.png',compress_level=2)
