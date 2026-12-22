"""Blender integration check. Run blender -b -t 2 -P tests/creature_lods.py -- OUTPUT_DIR."""
from pathlib import Path
import runpy
import struct
import sys

import bpy

out = Path(sys.argv[sys.argv.index('--') + 1]).resolve()
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.scene.render.fps = 30
bpy.ops.object.armature_add(enter_editmode=True)
rig = bpy.context.object
rig.data.edit_bones[0].name = 'root'
for n in range(69):
    b = rig.data.edit_bones.new('joint' + str(n))
    b.tail = (0, 0, 0.5)
    b.parent = rig.data.edit_bones[0]
bpy.ops.object.mode_set(mode='OBJECT')


def bind(obj, colour):
    mat = bpy.data.materials.new(obj.name)
    mat.use_nodes = True
    nt = mat.node_tree
    tex = nt.nodes.new("ShaderNodeTexImage")
    tex.image = bpy.data.images.new(obj.name, 16, 16)
    tex.image.generated_color = (*colour, 1)
    nt.links.new(tex.outputs[0], nt.nodes.get('Principled BSDF').inputs['Base Color'])
    obj.data.materials.append(mat)
    obj.modifiers.new("rig", 'ARMATURE').object = rig
    obj.vertex_groups.new(name='joint68').add(list(range(len(obj.data.vertices))), 1, 'REPLACE')


bpy.ops.mesh.primitive_uv_sphere_add(segments=256, ring_count=144)
body = bpy.context.object
body.name = 'Core'
bind(body, (0.03, 0.64, 0.84))
body.vertex_groups.new(name='KN_Body').add(list(range(len(body.data.vertices))), 1, 'REPLACE')
body.shape_key_add(name='Basis')
key = body.shape_key_add(name='Narrow')
for v in key.data:
    v.co.x *= .60
key.value = 1
bpy.ops.mesh.primitive_grid_add(x_subdivisions=24, y_subdivisions=24)
cape = bpy.context.object
cape.name = 'Cape'
bind(cape, (.87, .13, .03))
mask = cape.vertex_groups.new(name='KN_Cloth')
for v in cape.data.vertices:
    v.co = (.85*v.co.x, 1.02 - .12*v.co.y, .8*v.co.y)
    mask.add([v.index], min(1, max(0, (.76-v.co.z)*2)), 'REPLACE')

rig.animation_data_create()
for name in ['Idle', 'Walk', 'Run', 'Grab']:
    rig.animation_data.action = bpy.data.actions.new(name)
    rig.animation_data.action.use_fake_user = True
    root = rig.pose.bones['root']
    for frame, dx in [(1, 0), (10, .1), (20, 0)]:
        root.location.x = dx
        root.keyframe_insert(data_path="location", frame=frame)
sys.argv = ['export', '--', '--name', 'cloth_test', '--height', '600', '--object', 'Core',
            '--high-detail', '--garment', 'Cape', '--out', str(out)]
runpy.run_path(str(Path(__file__).resolve().parents[1]/'tools/export_creature_model.py'), run_name='__main__')
data = (out/'cloth_test.knm').read_bytes()
assert struct.unpack_from('<8s4H', data) == (b'KNCRMD03', 3, 600, 70, 4)
start = 48
for limit in (131072, 12000, 2500):
    nv, nf = struct.unpack_from('<II', data, start)
    assert 0 < nf <= limit and 0 < nv <= 65535
    if start == 48:
        assert nf > 65535
    start += 8
    skin = start + nv*10
    assert data[skin] == 69
    cloth = skin + nv*8 + nf*6
    dynamic = [i for i in range(nv) if data[cloth+5*i+2]]
    assert dynamic and all(struct.unpack_from('<H', data, cloth+5*i+3)[0] < nv for i in dynamic)
    if limit == 131072:
        # Only the unpainted core is narrow. Check the mixed shape was baked.
        assert max(struct.unpack_from('<h', data, start+10*i)[0] for i in range(min(dynamic))) == 2880
    start = cloth + nv*5
for i in range(4):
    assert struct.unpack_from("<HBB", data, start + i*20 + 16) == (19, 30, 1)
assert len(data) == start + 4*20 + 70*48*4*19
print('KNM3 Blender integration OK')
