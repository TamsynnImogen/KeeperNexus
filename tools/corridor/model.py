"""Blender background build. One Blender unit equals one Keeper subtile."""
import bpy, random, sys
from mathutils import Vector
from pathlib import Path
from math import sin,cos,pi
root=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(root/'tools/corridor'))
from materials import bake
dst=root/'art/corridor'
raw=root/'out/corridor/raw'
raw.mkdir(parents=True,exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
s=bpy.context.scene
s.render.engine='CYCLES'
s.cycles.samples=8
s.cycles.max_bounces=3
s.cycles.use_denoising=True
s.render.resolution_percentage=100
s.render.image_settings.file_format='PNG'
s.render.image_settings.color_mode='RGB'
s.view_settings.view_transform='Standard'
s.render.use_persistent_data=True
s.world=bpy.data.worlds.new('Slate studio')
s.world.color=(.135,.152,.21)
s.render.resolution_x=s.render.resolution_y=512
s.render.use_file_extension=True
rng=random.Random(10035)
# Row-major atlas. V is flipped when exporting.
palette=['303138','414043','282a30','38393f','514c47','201c1e','211b19','0a090c',
         'b7783e','e1ab69','76401d','463127','901b19','5c1218','a8450b','ffea8c']
names=['Flint','Slate','Blue basalt','Grey basalt','Worn arris','Charcoal','Black iron','Grout',
       'Antique gold','Polished gold','Copper','Bronzed iron','Madder','Wine','Emissive glass','Ivory']
def rgb(code):
    return tuple((int(code[i:i+2],16)/255)**2.2 for i in (0,2,4))+(1,)
mats=[]
for i,c in enumerate(palette):
    m=bpy.data.materials.new(names[i])
    m.diffuse_color=rgb(c)
    if not m.use_nodes: m.use_nodes=True
    tree=m.node_tree
    node=tree.nodes.new
    link=tree.links.new
    bs=tree.nodes.get('Principled BSDF')
    bs.inputs['Roughness'].default_value=(.33 if i in (8,9) else .49 if i in (6,10,11) else .78)
    bs.inputs['Metallic'].default_value=.96 if i in (6,8,9,10,11) else 0.0
    uv=node('ShaderNodeTexCoord');uv.location=(-990,90)
    noise=node('ShaderNodeTexNoise');noise.location=(-770,100)
    noise.inputs['Scale'].default_value=34 if i<5 else 23
    noise.inputs['Detail'].default_value=6
    noise.inputs['Roughness'].default_value=.69
    link(uv.outputs['UV'],noise.inputs['Vector'])
    ramp=node('ShaderNodeValToRGB');ramp.location=(-485,175)
    ramp.color_ramp.elements[0].position= .33
    ramp.color_ramp.elements[1].position=.68
    for el,mul in zip(ramp.color_ramp.elements,[.14,1.84] if i<5 else [.28,1.59]):
        el.color=tuple(v*mul for v in rgb(c)[:3])+(1,)
    link(noise.outputs['Fac'],ramp.inputs[0]);link(ramp.outputs[0],bs.inputs[0])
    if i < 5:
        # Warp fracture lines with the same grain that drives small chips.
        # Swatches cover a quarter of the sheet in each direction.
        fleck=node('ShaderNodeTexNoise')
        fleck.inputs['Scale'].default_value=112
        fleck.inputs['Roughness'].default_value=.64
        link(uv.outputs['UV'],fleck.inputs['Vector'])
        warp=node('ShaderNodeVectorMath')
        warp.operation='MULTIPLY_ADD'
        warp.inputs[1].default_value=(.064,.064,0)
        link(noise.outputs['Color'],warp.inputs[0])
        link(uv.outputs['UV'],warp.inputs[2])
        stone=node('ShaderNodeTexVoronoi')
        stone.feature='DISTANCE_TO_EDGE'
        stone.inputs['Scale'].default_value=10
        link(warp.outputs[0],stone.inputs['Vector'])
        seams=node('ShaderNodeValToRGB')
        seams.color_ramp.elements[0].color=(.06,.055,.047,1)
        seams.color_ramp.elements[1].position=.044
        seams.color_ramp.elements[1].color=(1,1,1,1)
        seams.color_ramp.elements.new(.019).color=(.22,.19,.18,1)
        seams.color_ramp.elements.new(.027).color=(1.54,1.40,1.18,1)
        link(stone.outputs['Distance'],seams.inputs[0])
        # Break up the cracks and leave scattered deposits of iron oxide.
        patina=node('ShaderNodeTexNoise')
        patina.inputs['Scale'].default_value=9
        patina.inputs['Detail'].default_value=6
        patina.inputs['Distortion'].default_value=.35
        link(uv.outputs['UV'],patina.inputs['Vector'])
        stain=node('ShaderNodeValToRGB')
        stain.color_ramp.elements[0].position=.35
        stain.color_ramp.elements[0].color=(.15,.102,.08,1)
        stain.color_ramp.elements[1].position=.59
        stain.color_ramp.elements[1].color=(1.14,1.19,1.26,1)
        stain.color_ramp.elements.new(.46).color=(.88,.665,.43,1)
        link(patina.outputs['Fac'],stain.inputs[0])
        def multiply(a,b,weight=None):
            mix=node('ShaderNodeMixRGB')
            mix.blend_type='MULTIPLY'
            mix.inputs[0].default_value=1
            if weight is not None:link(weight,mix.inputs[0])
            link(a,mix.inputs[1]);link(b,mix.inputs[2])
            return mix.outputs[0]
        fractured=node('ShaderNodeMapRange')
        fractured.inputs['From Min'].default_value=.32
        fractured.inputs['From Max'].default_value=.57
        link(patina.outputs['Fac'],fractured.inputs[0])
        broken=multiply(ramp.outputs[0],seams.outputs[0],fractured.outputs[0])
        link(multiply(broken,stain.outputs[0]),bs.inputs[0])
        grain=multiply(noise.outputs['Fac'],fleck.outputs['Fac'])
        height=multiply(grain,seams.outputs[0],fractured.outputs[0])
    bump=node('ShaderNodeBump');bump.location=(-380,-160)
    bump.inputs['Strength'].default_value=.60 if i<5 else .28
    bump.inputs['Distance'].default_value=.046 if i<5 else .035
    link(height if i<5 else noise.outputs['Fac'],bump.inputs['Height']);link(bump.outputs[0],bs.inputs['Normal'])
    if i==14:
        bs.inputs['Emission Color'].default_value=rgb(c)
        bs.inputs['Emission Strength'].default_value=4.8
    mats.append(m)

def group(name):
    global verts,faces,slots,part
    verts=[];faces=[];slots=[];part=name

def face(vs,m):
    faces.append(tuple(vs));slots.append(m)

def stack(rings,m,lip=None):
    n=len(rings[0]);start=len(verts)
    for ring in rings: verts.extend(ring)
    face(reversed(range(start,start+n)),m)
    for r in range(len(rings)-1):
        a=start+r*n
        for j in range(n):
            k=(j+1)%n
            face((a+j,a+k,a+n+k,a+n+j),lip if lip is not None and r==len(rings)-2 else m)
    a=start+n*(len(rings)-1)
    face(range(a,a+n),m)

def block(x,y,z,w,d,h,m,b=.025,taper=1,chipped=False):
    b=min(b,w*.19,d*.19,h*.38)
    chips=[rng.uniform(.42,2.95)*b for _ in range(8)] if chipped else []
    def row(scale,cut,up):
        a=w*.5*scale-cut;f=d*.5*scale-cut
        if chipped:
            p=[(-a+chips[0],-f),(a-chips[1],-f),(a,-f+chips[2]),(a,f-chips[3]),(a-chips[4],f),(-a+chips[5],f),(-a,f-chips[6]),(-a,-f+chips[7])]
        else: p=[(-a,-f),(a,-f),(a,f),(-a,f)]
        return [(x+u,y+v,z+up) for u,v in p]
    rings=[row(1,b,0),row(1,0,b),row(taper,0,h-b),row(taper,b,h)] if b else [row(1,0,0),row(taper,0,h)]
    stack(rings,m,4 if m<=3 else (9 if m==8 else m))

def lathe(x,y,rings,m,n=8):
    stack([[(x+r*cos((k+.5)*2*pi/n),y+r*sin((k+.5)*2*pi/n),z) for k in range(n)] for z,r in rings],m)

def plaque(x,y,z,coords,m,d=.024):
    # Extrude a CCW outline in XZ toward the viewer.
    stack([[(x+u,y-t,z+v) for u,v in coords] for t in (0,d)],m)

def mark(x,y,z,r):
    for side in (-1,1):
        p=[(.09*r,-r),(.77*r,0),(.09*r,r)]
        if side<0: p=[(-u,v) for u,v in reversed(p)]
        plaque(x,y,z,p,8 if side<0 else 9,.032)

def tie(x,y,z,r):
    plaque(x,y,z,[(a*r,b*r) for a,b in [(-1,-.52),(0,-.26),(1,-.52),(1,.52),(0,.26),(-1,.52)]],8)

def finish():
    mesh=bpy.data.meshes.new(part)
    mesh.from_pydata(verts,[],faces);mesh.update()
    for m in mats:mesh.materials.append(m)
    uv=mesh.uv_layers.new(name='Foundry UV')
    for poly,mat in zip(mesh.polygons,slots):
        poly.material_index=mat
        axis=max(range(3),key=lambda j:abs(poly.normal[j]))
        axes=[k for k in range(3) if k!=axis]
        pts=[(verts[i][axes[0]],verts[i][axes[1]]) for i in poly.vertices]
        # Fit each polygon within the correct swatch, with gutters for mipmaps.
        lo=[min(q[j] for q in pts) for j in range(2)]
        size=[max(.35,max(q[j] for q in pts)-lo[j]) for j in range(2)]
        for li,q in zip(poly.loop_indices,pts):
            a,b=[.07+.86*(q[j]-lo[j])/size[j] for j in range(2)]
            uv.data[li].uv=((mat%4+a)/4,1-(mat//4+1-b)/4)
    obj=bpy.data.objects.new(part,mesh);s.collection.objects.link(obj)
    return obj

def aim(o,at):
    o.rotation_euler=(Vector(at)-o.location).to_track_quat('-Z','Y').to_euler()

def light(loc,power,size,tint):
    lamp=bpy.data.lights.new('Softbox','AREA');lamp.energy=power;lamp.shape='DISK';lamp.size=size;lamp.color=tint
    ob=bpy.data.objects.new('Softbox',lamp);s.collection.objects.link(ob);ob.location=loc
    aim(ob,(0,0,0))
    return ob

key=light((-3,-3,6),520,3,(1,.88,.74))
rim=light((3,4,4),260,3,(.66,.78,1))
cam=bpy.data.objects.new('Camera',bpy.data.cameras.new('Ortho'));s.collection.objects.link(cam);s.camera=cam;cam.data.type='ORTHO'
def render(name,objects,loc,target,scale):
    for o in s.objects:
        if o.type=='MESH':o.hide_render=o not in objects
    cam.data.ortho_scale=scale;cam.location=loc;aim(cam,target)
    s.render.filepath=str(raw/(name+'.png'))
    bpy.ops.render.render(write_still=True)
    if name in ('plain','edge','corner','drain','flags','metals','crown'):
        bake(s,mats,name,dst,raw)

# A neutral overhead bake of the sixteen hand-picked procedural swatches.
group('Swatches')
for j in range(16): block(j%4-1.5,1.5-j//4,-.1,1,1,.1,j,0)
swatch=finish()
key.location=(-4,-3,7);rim.location=(4,3,7)
render('metals',[swatch],(0,0,8),(0,0,0),4)
bpy.data.objects.remove(swatch,do_unlink=True)
key.location=(-3,-3,6);rim.location=(3,4,4)

def plate(x,y,half,h,metal):
    lathe(x,y,[(h,.99*half),(h+.025,half),(h+.05,.93*half)],metal,8)
def bolt(x,y,z):
    lathe(x,y,[(z,.045),(z+.03,.043),(z+.048,.025)],9,6)

tiles=[]
for kind in ['plain','edge','corner','drain','flags']:
    group(kind)
    block(0,0,-.19,3,3,.15,7,0)
    for j in range(5):
        cuts=[-1.5]+([rng.uniform(-.92,-.64),rng.uniform(.18,.53)] if j%2 else [rng.uniform(-.35,.2),rng.uniform(.7,1.12)])+[1.5]
        for a,b in zip(cuts,cuts[1:]):
            block((a+b)/2,-1.2+.6*j,-.1,b-a-.033,.568,.094+rng.random()*.043,rng.choice([0,1,2,3]),rng.uniform(.05,.079),1,True)
    # The dark channel meets the wall plane at x=-1.5. The gold rail
    # only borders the walking side. The corner uses the same profile.
    if kind in ('edge','corner'):
        block(-1.24,0,.04,.52,3,.032,5,.006)
        for j in range(8):
            block(-1.286,-1.3125+.375*j,.067,.418,.355,.036,5,.015)
        # Stop the vertical rail at the crossbar. No stud behind the turn.
        length = 2.48 if kind == 'corner' else 3.0
        block(-.92,-1.5+length/2,.064,.12,length,.072,8,.018)
        for y in [-1.18,-.42,.42,1.18]:
            if kind != 'corner' or y < .92:
                bolt(-.92,y,.136)
        if kind=='corner':
            block(0,1.24,.11,3,.52,.024,5,.006)
            for j in range(8):
                block(-1.3125+.375*j,1.286,.134,.355,.418,.036,5,.015)
            block(.29,.92,.135,2.42,.12,.05,8,.015)
            for x in [-.92,-.42,.42,1.18]:bolt(x,.92,.185)
    if kind=='drain':
        block(0,0,.02,1.08,1.08,.05,11,.02,1,True)
        block(0,0,.068,.9,.9,.025,7,.01)
        for j in range(5):block(.2*j-.4,0,.09,.093,.85,.055,6,.017)
        for x in (-.45,.45):
            for y in (-.45,.45):bolt(x,y,.085)
    tile=finish();tiles.append(tile)
    render(kind,[tile],(0,0,8),(0,0,0),3)
    tile.location=(len(tiles)*3.3-10,0,0)

def pier(w):
    for z,h,b,t in [(0,.58,1,.87),(.58,1.19,.88,.85),(1.77,1.39,.75,.86),(3.16,.39,.67,1),(3.55,.45,.93,1.05)]:
        block(0,0,z,w*b,w*b,h,2 if z<3.5 else 1,.047,t,True)
    for side in range(4):
        start=len(verts)
        for z,d in [(.58,.45),(1.77,.39),(3.36,.345)]:tie(0,-w*d,z,w*.216)
        mark(0,-w*.364,2.5,w*.266)
        for j in range(start,len(verts)):
            x,y,z=verts[j]
            for _ in range(side): x,y=-y,x
            verts[j]=(x,y,z)

group('Pier')
pier(.70)
post=finish()
render('pier-top',[post],(0,0,10),(0,0,0),.76)
render('pier-side',[post],(0,-12,2),(0,0,2),4)
group('Lantern')
block(0,-.058,-.91,.24,.116,.79,6,.024,1,True)
mark(0,-.123,-.61,.102)
# Forged bracket and stepped, faceted cage. Emission is confined to the glass.
block(0,-.29,-.247,.087,.58,.08,11,.014)
lathe(0,-.545,[(-.899,.04),(-.8,.117),(-.779,.178),(-.702,.178),(-.66,.15)],11)
lathe(0,-.545,[(-.68,.13),(-.49,.193),(-.307,.121)],14)
lathe(0,-.545,[(-.51,.21),(-.473,.21)],6)
lathe(0,-.545,[(-.32,.17),(-.257,.17),(-.16,.096),(-.13,.04)],11)
lathe(0,-.545,[(-.145,.046),(-.07,.061),(0,.018)],6,6)
for k in range(4):
    stack([[(r*cos(k*pi/2+.6)+dx,-.545+r*sin(k*pi/2+.6)+dy,z) for dx,dy in [(-.015,-.015),(.015,-.015),(.015,.015),(-.015,.015)]] for z,r in [(-.69,.145),(-.49,.2),(-.3,.14)]],6)
lamp=finish()

group('Wayfinder')
block(0,0,0,.54,.54,.18,2,.033,.81,True)
block(0,0,.17,.44,.44,.27,1,.025,.8,True)
mark(0,-.212,.296,.104)
lathe(0,0,[(.428,.141),(.52,.099),(.56,.069)],8)
lathe(0,0,[(.54,.057),(1.64,.057)],6)
for z in (.96,1.51):lathe(0,0,[(z,.087),(z+.08,.087)],8)
lathe(0,0,[(1.61,.068),(1.71,.118),(1.875,.006)],11,5)
plaque(0,0,1.269,[(.025,-.27),(.877,-.27),(.609,-.006),(.916,.27),(.025,.27)],12)
mark(.314,-.026,1.27,.166)
sign=finish()

def wall(i):
    group('Wall '+str(i))
    for row,(a,z) in enumerate(zip([0,.52,1.29,2.14,3.05,3.58],[.52,1.29,2.14,3.05,3.58,4])):
        splits=[-1.5]+([rng.uniform(-.47,.47)] if (row+i)%2 else [-.62+rng.uniform(-.17,.16),.62+rng.uniform(-.17,.16)])+[1.5]
        d=.52 if row in (0,5) else rng.uniform(.365,.436)
        for start,end in zip(splits,splits[1:]):
            block((start+end)/2,.118,a,end-start-.019,d,z-a-.014,rng.choice([0,1,2,3]),.063,1,True)
    if i in (2,5):
        for z in (.52,2.14):tie(.61,-.16,z,.15)
    return finish()

walls=[wall(i) for i in range(6)]
render('facing',[walls[1]],(0,-13,2),(0,0,2),4)
group('Crown seal')
block(0,0,0,.94,.94,.22,2,.068,1,True)
plate(0,0,.4,.223,11)
start=len(verts);mark(0,0,0,.274)
for j in range(start,len(verts)):
    x,y,z=verts[j];verts[j]=(x,z,.274-y)
cap=finish()
render('crown',[cap],(0,0,8),(0,0,0),1)

# Keep a single editable kit, then use the same mesh data for game export.
assets=tiles+walls+[post,lamp,sign,cap]
for ob in assets:ob.hide_render=False
for i,ob in enumerate(walls):ob.location=(i*3.04-7.6,2.22,0)
post.location=(-2.92,-3.14,0)
lamp.location=(-2.92,-3.57,2.85)
sign.location=(-.93,-3,0)
cap.location=(1,-3,0)
cam.location=(6,-24,18);aim(cam,(0,0,1));cam.data.ortho_scale=20
s.render.resolution_x=1920;s.render.resolution_y=1080
s.render.use_persistent_data=False
bpy.context.preferences.filepaths.save_version=0
import runpy
runpy.run_path(str(root / "tools/corridor/studio.py"))
bpy.ops.wm.save_as_mainfile(filepath=str(dst/'Corridor.blend'))
