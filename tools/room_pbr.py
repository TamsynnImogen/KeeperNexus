"""Shared Blender utilities. Each room supplies its own recipe and seed."""
from pathlib import Path
import runpy
import bpy
import numpy as np

root = Path(__file__).resolve().parents[1]
out = root/'art'/room/'pbr'
out.mkdir(exist_ok=True)
png = runpy.run_path(str(root/'tools/corridor/materials.py'))['png']
rng = np.random.default_rng(seed)
y,x = (np.indices((512,512))+.5)/512.

def noise(cells, aspect=1.):
    grid = rng.standard_normal((cells+1, int(cells*aspect)+1))
    u,v = x*(grid.shape[1]-1),y*cells
    i,j = u.astype(int),v.astype(int)
    a,b = u-i,v-j
    a,b = a*a*(3-2*a),b*b*(3-2*b)
    return ((1-a)*grid[j,i]+a*grid[j,i+1])*(1-b)+((1-a)*grid[j+1,i]+a*grid[j+1,i+1])*b

def ramp(a,b,h):
    t = np.clip((h-a)/(b-a),0,1)
    return t*t*(3-2*t)

def write(name,colour,height,ao,rough,metal):
    dy,dx = np.gradient(height)
    normal = np.stack((-dx,-dy,np.ones_like(dx)),axis=2)
    normal /= np.linalg.norm(normal,axis=2,keepdims=True)
    orm = np.stack((ao,rough,metal),axis=2)
    for channel,array in [('base',colour),('normal',.5+.5*normal),('orm',orm)]:
        png(out/f'{name}-{channel}.png',array)

def studio_material(name):
    mat=bpy.data.materials.new(name)
    mat.use_nodes=True
    nodes=mat.node_tree.nodes
    link=mat.node_tree.links.new
    shader=nodes.get('Principled BSDF')
    def image(channel,y):
        tex=nodes.new('ShaderNodeTexImage')
        tex.location=(-790,y)
        tex.image=bpy.data.images.load(str(out/f'{name}-{channel}.png'))
        if channel!='base':
            tex.image.colorspace_settings.name='Non-Color'
        tex.image.pack()
        return tex.outputs[0]
    link(image('base',420),shader.inputs['Base Color'])
    normal=nodes.new('ShaderNodeNormalMap')
    normal.location=(-440,-300)
    link(image('normal',-280),normal.inputs['Color'])
    link(normal.outputs['Normal'],shader.inputs['Normal'])
    separate=nodes.new('ShaderNodeSeparateColor')
    separate.location=(-442,89)
    link(image('orm',60),separate.inputs['Color'])
    link(separate.outputs[1],shader.inputs['Roughness'])
    link(separate.outputs[2],shader.inputs['Metallic'])
    return mat
