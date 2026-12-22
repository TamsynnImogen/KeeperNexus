"""Orthographic Cycles material bakes. Keep the data channels linear."""
import bpy
import numpy as np
import struct
import zlib


def png(path, pixels):
    def chunk(tag, data):
        return struct.pack('>I', len(data)) + tag + data + struct.pack('>I', zlib.crc32(tag+data))
    h, w, channels = pixels.shape
    assert channels == 3
    buf = np.clip(pixels*255+.5, 0, 255).astype('uint8')
    data = b''.join(b'\0'+row.tobytes() for row in buf[::-1])
    path.write_bytes(b'\x89PNG\r\n\x1a\n' +
                     chunk(b'IHDR', struct.pack('>IIBBBBB', w,h,8,2,0,0,0)) +
                     chunk(b'IDAT', zlib.compress(data,6)) + chunk(b'IEND',b''))


def bake(scene, materials, name, dest, staging, emission=None):
    out = dest / 'pbr'
    out.mkdir(exist_ok=True)
    settings = scene.render.image_settings
    samples = scene.cycles.samples
    scene.cycles.samples = 4
    scene.cycles.use_denoising = False
    settings.file_format = 'OPEN_EXR'
    settings.color_depth = '16'
    scene.render.filepath = str(staging / 'linear.exr')
    for channel in ['base','normal','orm'] + (['emission'] if name == 'metals' or emission else []):
        restore = []
        for i, mat in enumerate(materials):
            tree = mat.node_tree
            bs = tree.nodes.get('Principled BSDF')
            output = tree.nodes.get('Material Output').inputs['Surface']
            temp = []
            def create(kind):
                n = tree.nodes.new('ShaderNode'+kind)
                temp.append(n)
                return n
            plug = tree.links.new
            emit = create('Emission')
            if channel == 'base':
                plug(bs.inputs['Base Color'].links[0].from_socket, emit.inputs[0])
            if channel == 'normal':
                # Orthographic plane faces +Z. Blender Y is the positive green axis.
                encode = create('VectorMath')
                encode.operation = 'MULTIPLY_ADD'
                encode.inputs[1].default_value = (.5,.5,.5)
                encode.inputs[2].default_value = (.5,.5,.5)
                plug(bs.inputs['Normal'].links[0].from_socket, encode.inputs[0])
                plug(encode.outputs[0],emit.inputs[0])
            if channel == 'orm':
                ao = create('AmbientOcclusion')
                ao.samples = 6
                ao.inputs['Distance'].default_value = .29
                combine = create('CombineXYZ')
                plug(ao.outputs['AO'],combine.inputs[0])
                rough = create('Math')
                rough.operation = 'MULTIPLY_ADD'
                rough.inputs[1].default_value = .28
                rough.inputs[2].default_value = bs.inputs['Roughness'].default_value-.14
                plug(tree.nodes.get('Noise Texture').outputs['Fac'],rough.inputs[0])
                plug(rough.outputs[0],combine.inputs[1])
                combine.inputs[2].default_value = bs.inputs['Metallic'].default_value
                plug(combine.outputs[0],emit.inputs[0])
            if channel == 'emission':
                emit.inputs[0].default_value = (0,0,0,1)
                if emission is not None:
                    emit.inputs[0].default_value = (emission.get(i,0),)*3 + (1,)
                elif i == 14:
                    # The lantern's glass UV runs from .093 to .159 along V.
                    # Concentrate the glow behind the cage with an amber rim.
                    split = create('SeparateXYZ')
                    plug(tree.nodes.get('Texture Coordinate').outputs['UV'],split.inputs[0])
                    ramp = create('ValToRGB')
                    ramp.color_ramp.interpolation = 'EASE'
                    ramp.color_ramp.elements[0].position = .094
                    ramp.color_ramp.elements[1].position = .160
                    for element in ramp.color_ramp.elements:
                        element.color = (.12,.037,.006,1)
                    ramp.color_ramp.elements.new(.124).color = (1,.51,.14,1)
                    plug(split.outputs[1],ramp.inputs[0])
                    plug(ramp.outputs[0],emit.inputs[0])
            plug(emit.outputs[0], output)
            restore.append((tree,bs,output,temp))
        bpy.ops.render.render(write_still=True)
        image = bpy.data.images.load(scene.render.filepath, check_existing=False)
        data = np.empty(len(image.pixels),dtype='float32')
        image.pixels.foreach_get(data)
        data = data.reshape(image.size[1],image.size[0],4)[:,:,:3]
        if channel == 'base':
            data = np.where(data <= .0031308, data*12.92, 1.055*np.maximum(data,0)**(1/2.4)-.055)
        png(out/(name+'-'+channel+'.png'),data)
        bpy.data.images.remove(image)
        for tree,bs,output,temp in restore:
            tree.links.new(bs.outputs[0],output)
            for node in temp:
                tree.nodes.remove(node)
    settings.file_format = 'PNG'
    settings.color_mode = 'RGB'
    settings.color_depth = '8'
    scene.cycles.samples = samples
    scene.cycles.use_denoising = True
