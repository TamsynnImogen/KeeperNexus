"""Set up the two studio softboxes and overview camera after baking."""
import bpy
from mathutils import Vector
from math import radians

scene = bpy.context.scene
pieces = scene.objects
for ob in list(pieces):
    if ob.name.startswith('Corner / '):
        bpy.data.objects.remove(ob,do_unlink=True)
for i in range(6):
    pieces[f'Wall {i}'].location = ((i-2.5)*3.15, 5.35, 0)
for i, name in enumerate(('plain','edge','corner','drain','flags')):
    pieces[name].location = ((i-2)*3.41, 2.92, 0)
pieces['Pier'].location = (-6.45,-5,0)
pieces['Lantern'].location = (-6.45,-5.40,2.65)
pieces['Wayfinder'].location = (-4.38,-4.84,0)
pieces['Crown seal'].location = (-2.17,-4.8,0)
# An assembled corner made of linked copies, so edits propagate from the kit.
def instance(name, xyz, angle=0):
    item = pieces[name].copy()
    item.name = 'Corner / ' + name
    scene.collection.objects.link(item)
    item.location = xyz
    if name == 'Pier':
        item.scale.z=1.014
    item.rotation_euler.z = radians(angle)

instance('Wall 3', (3.32,-4.76,0), 45)
instance('Wall 2', (5.44,-4.76,0), -45)
instance('Pier', (4.38,-3.70,0))
instance('Pier', (2.26,-5.82,0))
instance('Pier', (6.50,-5.82,0))
instance('Lantern', (5.21,-5.04,2.76), -45)
instance('corner', (4.38,-5.82,0),45)


glow = bpy.data.lights.new('Lamp glow','POINT')
glow.energy = 64
glow.color = (1,.42,.09)
glow.shadow_soft_size = .38
bulb = bpy.data.objects.new('Corner / Warmth',glow)
scene.collection.objects.link(bulb)
bulb.location = (4.47,-5.69,2.27)
fill = bpy.data.lights.new('Bounce','AREA')
fill.energy = 260
fill.size = 5
ob = bpy.data.objects.new('Corner / Fill',fill)
scene.collection.objects.link(ob)
ob.location = (3,-8,5)
def look_at(obj, point):
    obj.rotation_euler = (Vector(point)-obj.location).to_track_quat('-Z','Y').to_euler()
look_at(ob,(4,-5,2))
for ob,loc,power,width,tint in [
    (pieces['Softbox'],(-7,-8,11),2600,8,(1,.82,.65)),
    (pieces['Softbox.001'],(8,1,9),1900,7,(.74,.85,1))]:
    ob.location=loc
    ob.data.energy=power
    ob.data.size=width
    ob.data.color=tint
    look_at(ob,(0,0,1))
scene.world.color=(.16,.17,.21)
scene.camera.location=(0,-24,24)
look_at(scene.camera,(0,0,1.09))
scene.camera.data.ortho_scale=21.75
scene.render.resolution_x=2048
scene.render.resolution_y=1280
scene.render.filepath='//studio.png'
scene.cycles.samples=14
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type=='VIEW_3D':
            space=area.spaces.active
            space.region_3d.view_distance=18
            space.region_3d.view_location=(0,0,1)
            space.shading.color_type='MATERIAL'
            space.overlay.show_extras=False
