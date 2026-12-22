"""Cook the Avatar's authored GLBs to the renderer's KNCRMD03 room variants.

Requires numpy, Pillow and libmeshoptimizer. Inputs are the empty bed, sleeping
Avatar and occupied Submission Frame GLBs; the standing Guardian ships as a
separate native model. --local-body includes the local head and skin overlay.
"""
import argparse
import ctypes as ct
import ctypes.util
import io
import json
import math
import struct
from pathlib import Path

import numpy as np
from PIL import Image
from convert_world_textures_ktx2 import convert


class Scene:
    def __init__(self, path):
        data = path.read_bytes()
        size = struct.unpack_from('<I', data, 12)[0]
        self.doc = json.loads(data[20:20+size])
        self.data = data[28+size:]
        self.nodes = self.doc['nodes']
        self.parents = {child: i for i, node in enumerate(self.nodes) for child in node.get('children', [])}
        self.channels = {}
        for anim in self.doc.get('animations', []):
            for ch in anim['channels']:
                target = ch['target']
                if 'node' not in target:
                    continue
                sample = anim['samplers'][ch['sampler']]
                times = self.access(sample['input']).ravel()
                values = self.access(sample['output']).reshape(len(times), -1)
                self.channels[target['node'], target['path']] = times, values

    def access(self, index):
        a = self.doc['accessors'][index]
        dtype = np.dtype({5121:'u1',5123:'<u2',5125:'<u4',5126:'<f4'}[a['componentType']])
        width = {'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4,'MAT4':16}[a['type']]
        result=np.zeros((a['count'],width),dtype)
        if 'bufferView' in a:
            v=self.doc['bufferViews'][a['bufferView']]
            result=np.ndarray(result.shape,dtype,self.data,v.get('byteOffset',0)+a.get('byteOffset',0),
                              strides=(v.get('byteStride',dtype.itemsize*width),dtype.itemsize))
        if 'sparse' in a:
            sparse=a['sparse'];ii=sparse['indices'];vv=sparse['values']
            def offset(field):
                return self.doc['bufferViews'][field['bufferView']].get('byteOffset',0)+field.get('byteOffset',0)
            ids=np.frombuffer(self.data,{5121:'u1',5123:'<u2',5125:'<u4'}[ii['componentType']],sparse['count'],offset(ii))
            value=np.frombuffer(self.data,dtype,sparse['count']*width,offset(vv)).reshape(-1,width)
            result=result.copy();result[ids]=value
        return result

    def value(self, node, path, t, fallback):
        keys = self.channels.get((node,path))
        if keys is None:
            return np.asarray(self.nodes[node].get(path,fallback), dtype=float)
        tt, vv = keys
        i = min(int(np.searchsorted(tt,t)), len(tt)-1)
        if i == 0 or t >= tt[-1]:
            return vv[i].astype(float)
        alpha = (t-tt[i-1])/(tt[i]-tt[i-1])
        a,b = vv[i-1],vv[i]
        if path=='rotation' and a@b<0:
            b=-b
        return a*(1-alpha)+b*alpha

    def world(self,t):
        cache = {}
        def visit(i):
            if i not in cache:
                n=self.nodes[i]
                if 'matrix' in n:
                    m=np.reshape(n['matrix'],(4,4)).T
                else:
                    q=self.value(i,'rotation',t,[0,0,0,1])
                    x,y,z,w=q/np.linalg.norm(q)
                    rot=np.array([[1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w)],
                                  [2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w)],
                                  [2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y)]])
                    m=np.eye(4)
                    m[:3,:3]=rot*self.value(i,'scale',t,[1,1,1])
                    m[:3,3]=self.value(i,'translation',t,[0,0,0])
                cache[i]=visit(self.parents[i])@m if i in self.parents else m
            return cache[i]
        for i in range(len(self.nodes)):visit(i)
        return cache

    def under_rig(self,i):
        while i in self.parents:
            i=self.parents[i]
            if self.nodes[i]['name']=='Guardian | Pose':return True
        return False

    def image(self,index):
        bv=self.doc['bufferViews'][self.doc['images'][index]['bufferView']]
        start=bv.get('byteOffset',0)
        return Image.open(io.BytesIO(self.data[start:start+bv['byteLength']])).convert('RGB')


def simplified(indices,positions,count):
    indices=np.ascontiguousarray(indices,np.uint32).ravel()
    if count>=len(indices):return indices
    vertices=np.ascontiguousarray(positions,np.float32)
    result=np.empty_like(indices)
    n=simplify(result.ctypes.data,indices.ctypes.data,len(indices),vertices.ctypes.data,len(vertices),
               12,max(3,count-count%3),.18,0,None)
    return result[:n] if n else indices


def ellipsoid(center,radii):
    vertices=[];faces=[]
    for j in range(11):
        theta=math.pi*j/10
        for k in range(16):
            a=k*math.tau/16
            vertices.append(np.array(center)+np.array(radii)*[math.sin(theta)*math.cos(a),math.cos(theta),math.sin(theta)*math.sin(a)])
    for j in range(10):
        for k in range(16):
            i=16*j+k; nxt=16*j+(k+1)%16
            if j:faces.append((i,nxt,i+16))
            if j<9:faces.append((nxt,nxt+16,i+16))
    return np.asarray(vertices),np.asarray(faces,np.uint32).ravel()


def cook(scene, name, out, actor, fps, frames, scale, loop=False, local_body=False):
    g=scene.doc
    world=scene.world(0)
    # GLB is Y-up. Map X is mirrored and positive map Y is south.
    tr=np.array([[-scale,0,0,0],[0,0,-scale,0],[0,scale,0,0],[0,0,0,1.]])
    inv=np.linalg.inv(tr)
    palette=[('static',0,0)]
    rest=[np.eye(4)]
    primitives=[]
    tiles={}
    luminous=set()
    def bone(key,mat=None):
        if key not in palette:
            palette.append(key);rest.append(np.eye(4) if mat is None else mat)
        return palette.index(key)
    def tile(key,image):
        if key not in tiles:tiles[key]=image()
        return list(tiles).index(key)
    def color_tile(rgb):
        return tile(tuple(rgb),lambda:Image.new('RGB',(8,8),tuple(rgb)))
    def rigid_weights(length,b):
        joints=np.zeros((length,4),'u1');joints[:,0]=b
        weights=np.zeros_like(joints);weights[:,0]=255
        return joints,weights
    for i,node in enumerate(scene.nodes):
        if 'mesh' not in node or actor!=scene.under_rig(i):continue
        is_body=node['name'].startswith('Avatar | HIMBO')
        if is_body and not local_body:continue
        for prim in g['meshes'][node['mesh']]['primitives']:
            at=prim['attributes'];pos=scene.access(at['POSITION']).astype(float)
            indices=scene.access(prim['indices']).ravel()
            mat=g['materials'][prim['material']]
            pbr=mat.get('pbrMetallicRoughness',{})
            if 'baseColorTexture' in pbr:
                img=g['textures'][pbr['baseColorTexture']['index']]['source']
                slot=tile(img,lambda:scene.image(img))
                uv=scene.access(at['TEXCOORD_0']).clip(0,1)
            else:
                rgb=np.array(pbr.get('baseColorFactor',[1,1,1])[:3])
                rgb=np.where(rgb<.0031308,12.92*rgb,1.055*rgb**(1/2.4)-.055)
                slot=color_tile((rgb.clip(0,1)*255).astype(int))
                uv=np.full((len(pos),2),.5)
                if mat['name'].startswith('Arcana |'):luminous.add(slot)
            if 'skin' in node:
                skin=g['skins'][node['skin']]
                bind=scene.access(skin['inverseBindMatrices']).reshape(-1,4,4).transpose(0,2,1)
                remap=np.array([bone(('joint',n,0),m) for n,m in zip(skin['joints'],bind)],'u1')
                joints=remap[scene.access(at['JOINTS_0'])]
                w=scene.access(at['WEIGHTS_0']).astype(float)
                w/=np.maximum(w.sum(axis=1,keepdims=True),1.e-10)
                weights=np.rint(w*255).astype('i4')
                weights[np.arange(len(pos)),np.argmax(w,axis=1)]+=255-weights.sum(axis=1)
                weights=weights.astype('u1')
            else:
                # Share each movable limb or ornament's parent transform; static
                # decorative meshes use one identity palette entry.
                chain=i
                while chain not in {n for n,p in scene.channels if p!='weights'} and chain in scene.parents:
                    chain=scene.parents[chain]
                dynamic=any((chain,p) in scene.channels for p in ('rotation','translation','scale'))
                xf=np.linalg.inv(world[chain])@world[i] if dynamic else world[i]
                pos=pos@xf[:3,:3].T+xf[:3,3]
                joints,weights=rigid_weights(len(pos),bone(('node',chain,0)) if dynamic else 0)
                if prim.get('targets'):
                    delta=scene.access(prim['targets'][0]['POSITION'])
                    assert not dynamic and np.abs(delta[:,[0,2]]).max()<.0001
                    maximum=float(np.max(abs(delta[:,1])))
                    if maximum>1.e-6:
                        for sign in (-1,1):
                            mask=delta[:,1]*sign>0
                            joints[mask,1]=bone(('morph',i,sign*maximum))
                            weights[mask,1]=np.rint(abs(delta[mask,1])*255/maximum).astype('u1')
                            weights[mask,0]=255-weights[mask,1]
            primitives.append((pos,uv,indices,joints,weights,slot))
    if name=='avatar_rest' and not local_body:
        # Original closed-eyed, low-detail head for the distributable mesh.
        # The local body overlay can instead retain its own skinned head and hands.
        node=next(i for i,n in enumerate(scene.nodes) if n['name']=='NPC Head [Head]')
        b=palette.index(('joint',node,0))
        skin=color_tile((125,83,64));lid=color_tile((65,43,36))
        for c,r,slot in [((0,2.081,.012),(.079,.122,.086),skin),
                         ((0,2.073,.091),(.018,.030,.022),skin),
                         ((-.033,2.10,.087),(.020,.0026,.005),lid),
                         ((.033,2.10,.087),(.020,.0026,.005),lid),
                         ((0,2.036,.088),(.024,.0024,.004),lid)]:
            p,idx=ellipsoid(c,r);j,w=rigid_weights(len(p),b)
            primitives.append((p,np.full((len(p),2),.5),idx,j,w,slot))
    assert primitives and len(palette)<=256
    grid=math.ceil(math.sqrt(len(tiles)));size=1024 if actor else 512
    width=size//grid;atlas=Image.new('RGB',(size,size))
    for k,im in enumerate(tiles.values()):
        atlas.paste(im.resize((width,width),Image.Resampling.LANCZOS),((k%grid)*width,(k//grid)*width))
    # The native renderer draws the trailing rune faces with its emissive pass.
    # Two isolated swatches near the atlas corner encode silver cores and violet rims.
    rune_uv={}
    for k,slot in enumerate(sorted(luminous)):
        x=size-3-k*6
        color=list(tiles.values())[slot].getpixel((0,0))
        atlas.paste(color,(x-2,size-5,x+3,size))
        rune_uv[slot]=[(x+.5)/size,(size-2.5)/size]
    primitives.sort(key=lambda p:p[-1] in luminous)
    png=out/(name+'.png');atlas.save(png);convert(png,terrain=False);png.unlink()
    total=sum(len(p[2])//3 for p in primitives)
    levels=[]
    for budget in (18000,6500,1800):
        verts=[];skins=[];faces=[];count=0
        for pos,uv,idx,j,w,slot in primitives:
            chosen=simplified(idx,pos,max(6,int(len(idx)*min(1,budget/total))))
            used,ids=np.unique(chosen,return_inverse=True)
            xyz=np.rint((pos[used]@tr[:3,:3].T)*16)
            assert np.max(abs(xyz))<32768
            tx=((uv[used]*(width-1)+.5)+np.array([slot%grid,slot//grid])*width)/size
            if slot in rune_uv:tx[:]=rune_uv[slot]
            verts.append(np.rint(np.column_stack((xyz,tx*65535))).astype('<u2').tobytes())
            skins.append(np.column_stack((j[used],w[used])).astype('u1').tobytes())
            faces.append((ids+count).astype('<u2').tobytes());count+=len(used)
        nf=sum(map(len,faces))//6
        assert count<65536 and nf<=131072,(name,count,nf)
        cloth=b''.join(struct.pack('<HBH',i,0,65535) for i in range(count))
        levels.append(struct.pack('<II',count,nf)+b''.join(verts+skins+faces)+cloth)
    poses=[]
    for frame in range(frames):
        t=frame/fps;current=scene.world(t);matrices=[]
        for k,(kind,i,value) in enumerate(palette):
            m=np.eye(4)
            if kind in ('joint','node'):m=current[i]@rest[k]
            if kind=='morph':m[1,3]=scene.value(i,'weights',t,[0])[0]*value
            matrices.append((tr@m@inv)[:3])
        poses.append(np.array(matrices,'<f4').tobytes())
    header=struct.pack('<8s4H32s',b'KNCRMD03',3,690,len(palette),1,(name+'.png').encode())
    (out/(name+'.knm')).write_bytes(header+b''.join(levels)+struct.pack('<16sHBB',b'Idle',frames,fps,loop)+b''.join(poses))
    print(name,len(palette),'bones',frames,'samples',flush=True)


if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__)
    for key in ('bed','sleep','frame','out'):ap.add_argument('--'+key,type=Path,required=True)
    ap.add_argument('--local-body',action='store_true')
    args=ap.parse_args();args.out.mkdir(parents=True,exist_ok=True)
    lib=ct.CDLL(ctypes.util.find_library('meshoptimizer') or 'libmeshoptimizer.so')
    simplify=lib.meshopt_simplify;simplify.restype=ct.c_size_t
    simplify.argtypes=[ct.c_void_p,ct.c_void_p,ct.c_size_t,ct.c_void_p,ct.c_size_t,ct.c_size_t,ct.c_size_t,ct.c_float,ct.c_uint,ct.c_void_p]
    cook(Scene(args.bed),'avatar_bed',args.out,False,1,1,355,True)
    sleep=Scene(args.sleep)
    for actor,name in [(False,'avatar_quilt'),(True,'avatar_rest')]:
        cook(sleep,name,args.out,actor,15,72,355,True,args.local_body)
    frame=Scene(args.frame)
    for actor,name in [(False,'avatar_frame'),(True,'avatar_braced')]:
        cook(frame,name,args.out,actor,15,97,280)
