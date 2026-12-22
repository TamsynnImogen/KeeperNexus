"""Create native Blender armatures and bone-parented equipment from fresh profile geometry."""
import sys
from pathlib import Path
import json
import math
import runpy

import bpy
from mathutils import Euler, Matrix, Vector

sys.path.insert(0,str(Path(__file__).resolve().parent))
from roster import PACK,BUILD,MODELS,ROOT
from motion import CLIPS,ONCE,move

code=sys.argv[-1]
data=json.loads((BUILD/'sculpts'/f'{code}.json').read_text())
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.preferences.filepaths.save_version=0
scene=bpy.context.scene
scene.render.fps=30
scene.frame_start=1
scene.frame_end=60
rig=bpy.data.objects.new(code,bpy.data.armatures.new(code+' skeleton'))
scene.collection.objects.link(rig)
bpy.context.view_layer.objects.active=rig
rig.select_set(True)
bpy.ops.object.mode_set(mode='EDIT')
for name,(parent,h) in data['bones'].items():
    bone=rig.data.edit_bones.new(name)
    bone.head=Vector(h)*.02
    bone.tail=bone.head+Vector((0,.067,0))
    if parent:
        bone.parent=rig.data.edit_bones[parent]
bpy.ops.object.mode_set(mode='OBJECT')
rig.data.display_type='STICK'
rig.show_in_front=False
material=bpy.data.materials.new(code+' pigment atlas')
material.use_nodes=True
tree=material.node_tree
shader=tree.nodes.get('Principled BSDF')
shader.inputs['Roughness'].default_value=.68
image=tree.nodes.new('ShaderNodeTexImage')
image.location=(-420,300)
image.image=bpy.data.images.load(str(PACK/'Textures'/f'{code}_colour.png'))
image.image.pack()
tree.links.new(image.outputs['Color'],shader.inputs['Base Color'])
for label,y in [('normal',-440),('orm',-50)]:
    tex=tree.nodes.new('ShaderNodeTexImage')
    tex.location=(-740,y)
    tex.image=bpy.data.images.load(str(PACK/'Textures'/f'{code}_{label}.png'))
    tex.image.colorspace_settings.name='Non-Color'
    tex.image.pack()
    node=tree.nodes.new('ShaderNodeNormalMap' if label=='normal' else 'ShaderNodeSeparateColor')
    node.location=(-320,y)
    tree.links.new(tex.outputs['Color'],node.inputs['Color'])
    if label=='normal':
        node.inputs['Strength'].default_value=.65
        tree.links.new(node.outputs['Normal'],shader.inputs['Normal'])
    else:
        tree.links.new(node.outputs['Green'],shader.inputs['Roughness'])
        tree.links.new(node.outputs['Blue'],shader.inputs['Metallic'])
items=[]
for name,part in data['parts'].items():
    mesh=bpy.data.meshes.new(code+' '+name)
    mesh.from_pydata([tuple(.02*v for v in p) for p in part['vertices']],[],part['faces'])
    mesh.update()
    assert not mesh.validate(),name
    uv=mesh.uv_layers.new()
    uv.data.foreach_set('uv',[v for pair in part['uv'] for v in pair])
    for face in mesh.polygons:
        face.use_smooth=len(face.vertices)==4
    obj=bpy.data.objects.new(name,mesh)
    scene.collection.objects.link(obj)
    obj.data.materials.append(material)
    obj.parent=rig
    if name=='Body':
        for b,indices in part['groups'].items():
            if indices:obj.vertex_groups.new(name=b).add(indices,1,'REPLACE')
        for b,values in part.get('weights',{}).items():
            group=obj.vertex_groups.get(b) or obj.vertex_groups.new(name=b)
            for w,indices in values.items():group.add(indices,float(w),'REPLACE')
        obj.modifiers.new('Skeleton','ARMATURE').object=rig
        body=obj
    else:
        b,=part['groups']
        obj.parent_type='BONE'
        obj.parent_bone=b
        # Put the local origin on the joint, so new equipment can use the same socket.
        mesh.transform(Matrix.Translation(-rig.data.bones[b].head_local))
        obj.location=(0,-rig.data.bones[b].length,0)
        obj['socket']=b
        items.append(obj)
bpy.context.view_layer.update()
rig.animation_data_create()
anim=rig.animation_data
for b in rig.pose.bones:
    b.rotation_mode='QUATERNION'
root=rig.pose.bones['Root']
for name,n in CLIPS.items():
    act=bpy.data.actions.new(name)
    act.use_fake_user=True
    anim.action=act
    end=n if name in ONCE else n+1
    for f in range(end):
        t=f/(end-1)
        angles,travel=move(code,data,name,t)
        for b in rig.pose.bones:
            b.rotation_quaternion=Euler(tuple(map(math.radians,angles.get(b.name,(0,0,0))))).to_quaternion()
            b.keyframe_insert('rotation_quaternion',frame=f+1)
        root.location=Vector(travel)*.02
        root.keyframe_insert('location',frame=f+1)
    # Measure floor contact on the skinned body, independent of optional props.
    grounded=name in ('Sleep','Relax','Die','Dying','Corpse')
    if grounded or (name!='Grab' and data['kind'] not in ('flyer','spirit') and code!='fairy'):
        keys=[]
        for f in range(end):
            scene.frame_set(f+1)
            obj=body.evaluated_get(bpy.context.evaluated_depsgraph_get())
            z=min(c[2] for c in obj.bound_box)
            contact=grounded or name in ('Walk','Drag','Idle')
            delta=-z if contact else max(-z,0)
            keys.append(root.location.copy()+Vector((0,0,delta)))
        for i,pos in enumerate(keys):
            root.location=pos
            root.keyframe_insert('location',frame=i+1)
    tr=anim.nla_tracks.new()
    tr.name=name
    tr.strips.new(name,1,act)
    tr.mute=True
    anim.action=None
for b in rig.pose.bones:
    b.matrix_basis=Matrix.Identity(4)
scene.frame_set(1)
bpy.ops.object.select_all(action='SELECT')
for sub in ('GLB','Blender','fxdata/models'):
    (PACK/sub).mkdir(exist_ok=True,parents=True)
bpy.ops.export_scene.gltf(filepath=str(PACK/'GLB'/f'{code}.glb'),export_format='GLB',use_selection=True,
                          export_animations=True,export_animation_mode='NLA_TRACKS',export_image_format='AUTO')
anim.action=bpy.data.actions['Idle']
anim.action_slot=anim.action.slots[0]
scene.frame_set(1)
bpy.ops.object.select_all(action='DESELECT')
body.select_set(True)
bpy.context.view_layer.objects.active=body
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type=='VIEW_3D':
            space=area.spaces.active
            space.overlay.show_extras=False
            space.overlay.show_bones=False
            space.overlay.show_floor=False
            space.shading.color_type='TEXTURE'
            space.region_3d.view_distance=3.6
            space.region_3d.view_location=(0,0,.95)
            space.region_3d.view_rotation=Euler((1.32,0,.26)).to_quaternion()
bpy.ops.wm.save_as_mainfile(filepath=str(PACK/'Blender'/f'{code}.blend'),compress=True)
# The stock renderer consumes four influence indices per vertex in the same bind space.
anim.action=None
for b in rig.pose.bones:
    b.matrix_basis=Matrix.Identity(4)
scene.frame_set(1)
bpy.context.view_layer.update()
for obj in items:
    b=obj.parent_bone
    obj.parent=None
    obj.matrix_world=Matrix.Identity(4)
    obj.data.transform(Matrix.Translation(rig.data.bones[b].head_local))
    obj.vertex_groups.new(name=b).add(list(range(len(obj.data.vertices))),1,'REPLACE')
    obj.select_set(True)
if items:
    bpy.ops.object.join()
sys.argv=['export','--','--name',code,'--height',str(MODELS[code][1]),'--faces','8050',
          '--texture-size','1024','--out',str(PACK/'fxdata/models')]
runpy.run_path(str(ROOT/'tools/export_creature_model.py'),run_name='__main__')
