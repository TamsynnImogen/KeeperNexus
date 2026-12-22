"""Check the installed previews against the untouched local game data."""
from pathlib import Path
from hashlib import file_digest
import struct

from PIL import Image

root = Path(__file__).resolve().parents[2]
base = root / 'out/stock-run/fxdata'
old = root / 'out/corridor/baseline/fxdata'
new = root / 'out/corridor/originals/fxdata'
mesh = root / 'art/corridor/mesh'

def digest(path):
    with path.open('rb') as f:
        return file_digest(f, 'sha256').digest()


def sections(path):
    data = path.read_bytes()
    assert len(data) <= 512 * 1024 and data.startswith(b'KNWPANEL')
    parts = []
    pos = 8
    while pos < len(data):
        start = pos
        n, faces, frames = struct.unpack_from('<HHH',data,pos)
        assert 0 < n <= 4096 and 0 < faces <= 4096 and not frames
        pos += 6 + n * 10
        for a,b,c,_ in struct.iter_unpack('<HHHB',data[pos:pos + faces * 7]):
            assert max(a,b,c) < n
        pos += faces * 7
        parts.append(data[start:pos])
    assert pos == len(data) and len(parts) == 205
    return parts


def swatches(part, span=1):
    count = struct.unpack_from('<H',part)[0]
    vertices = struct.iter_unpack('<hhhHH',part[6:6+count*10])
    return {4*(v//16384) + (u*span//16384) for _,_,_,u,v in vertices}


def check_rail(pier):
    # Read the metallic mask from the actual bakes and compare its inside
    # edge to the widest vertex in the pier. Leave room for wall deformation.
    count = struct.unpack_from('<H',pier)[0]
    vertices = struct.iter_unpack('<hhhHH',pier[6:6+count*10])
    radius = max(max(abs(x),abs(y)) for x,y,*_ in vertices) / 256
    pbr = mesh.parent/'pbr'
    with Image.open(pbr/'edge-orm.png') as source:
        edge = source.getchannel('B')
    with Image.open(pbr/'corner-orm.png') as source:
        corner = source.getchannel('B')
    start,_,end,_ = edge.point(lambda x: 255 if x > 128 else 0).getbbox()
    centre = (start+end)//2
    assert start*3/512 > radius+.12, 'Pier intersects the rail clearance'
    assert end/512 < .223, 'Rail outside the shader apron'
    assert min(edge.getpixel((centre,i)) for i in range(512)) > 128
    for i in range(centre,512):
        assert min(corner.getpixel((centre,i)),corner.getpixel((i,centre))) > 128, i


def check_materials():
    pbr = root/'art/corridor/pbr'
    names = ('plain','flags','edge','corner','drain','metals','crown')
    with (new/'corridor-pbr.ktx2').open('rb') as stream:
        header = stream.read(104)
        assert header[:12] == b'\xabKTX 20\xbb\r\n\x1a\n'
        assert struct.unpack_from('<6I',header,12) == (37,1,512,512,0,21)
        offset, size = struct.unpack_from('<QQ',header,80)
        assert size == 21*512*512*4
        stream.seek(offset)
        for name in names:
            for channel in ('base','normal','orm'):
                layer = Image.frombytes('RGBA',(512,512),stream.read(512*512*4))
                with Image.open(pbr/f'{name}-{channel}.png') as source:
                    assert layer.convert('RGB').tobytes() == source.tobytes(), (name,channel)
                alpha = layer.getchannel('A')
                if channel == 'orm' and name == 'metals':
                    with Image.open(pbr/'metals-emission.png') as glow:
                        assert alpha.tobytes() == glow.getchannel('R').tobytes()
                    lo,hi = alpha.getextrema()
                    assert lo == 0 and hi > 200
                else:
                    expected = 0 if channel == 'orm' else 255
                    assert alpha.getextrema() == (expected,expected)
        assert not stream.read()


def check_heartbeat(poses, triangles):
    # Mirror mesh_coordinate's signed lroundf(delta * blend), then the
    # renderer's truncating division for a single-slab Heart.
    def normal(a, b, c):
        x,y,z = b[0]-a[0], b[1]-a[1], b[2]-a[2]
        u,v,w = c[0]-a[0], c[1]-a[1], c[2]-a[2]
        return y*w-z*v, z*u-x*w, x*v-y*u

    keys = [struct.unpack('<%dh' % (len(pose)//2), pose) for pose in poses]
    rest = list(struct.iter_unpack('<hhh', poses[0]))
    faces = [(a,b,c,normal(rest[a],rest[b],rest[c])) for a,b,c,_ in triangles]
    for frame,(start,end) in enumerate(zip(keys,keys[1:])):
        for step in range(8):
            coords = [x + (1 if y>=x else -1)*((abs(y-x)*step+4)//8)
                      for x,y in zip(start,end)]
            for divisor in (1,3):
                points = [(int(x/divisor),int(y/divisor),int(z/divisor))
                          for x,y,z in zip(*[iter(coords)]*3)]
                for a,b,c,(u,v,w) in faces:
                    x,y,z = normal(points[a],points[b],points[c])
                    assert x*u+y*v+z*w > 0, ('Heart face collapsed or flipped',frame,step,divisor,a,b,c)


def check_heart(fx):
    art = root/'art/heart'
    assert (fx/'heart-v1.flag').exists()
    assert not any((d/'heart-v1.flag').exists() for d in (old,base))
    for file,magic,counts,limit in [
            ('dungeon-heart.dat',b'KNWHART2',[0,0,13],512*1024),
            ('heart-fittings.dat',b'KNHRFIT1',[0,0],64*1024)]:
        data = (fx/file).read_bytes()
        assert data == (art/'mesh'/file).read_bytes()
        assert data[:8] == magic and len(data) <= limit
        pos = 8
        for part,count in enumerate(counts):
            n,faces,frames = struct.unpack_from('<HHH',data,pos)
            assert frames == count and 0 < n <= 12288 and 0 < faces <= 4096
            pos += 6
            vertices = list(struct.iter_unpack('<hhhHH', data[pos:pos+n*10]))
            slots = [u//16384 + 4*(v//16384) for x,y,z,u,v in vertices]
            if file == 'heart-fittings.dat' and part == 0:
                # The renderer displaces only slot 15, with a separate UV strip per tongue.
                flames = [(u-49152)*7//16384 for (_,_,_,u,v),slot in zip(vertices,slots) if slot==15]
                assert set(flames)==set(range(7))
            elif file == 'heart-fittings.dat':
                assert 14 in slots and 15 not in slots
                assert all(u%16384 < 8192 for _,_,_,u,_ in vertices), 'Invalid wall UV'
            elif part == 0:
                assert {8,9,10,13,14} <= set(slots), 'Missing seal or channel material'
            pos += n*10
            for a,b,c,_ in struct.iter_unpack('<HHHB',data[pos:pos+faces*7]):
                assert max(a,b,c) < n
                assert slots[a] == slots[b] == slots[c], 'Heart triangle crosses material boundary'
            pos += faces*7
            if frames:
                poses = [data[pos+i*n*6:pos+(i+1)*n*6] for i in range(frames)]
                assert poses[0] == poses[-1] and len(set(poses)) >= 9
                if fx == new:  # Both previews are checked against the same source bytes.
                    triangles = struct.iter_unpack('<HHHB',data[pos-faces*7:pos])
                    check_heartbeat(poses, triangles)
                pos += frames*n*6
        if file == 'dungeon-heart.dat':
            heights = struct.unpack('<2401h',data[pos:])
            assert 0 <= min(heights) and max(heights) <= 560
            posts = {(x*48//256,y*48//256) for y in range(48) for x in range(48)
                     if heights[y*49+x] > 256}
            assert {(1,1),(7,1),(7,7),(1,7)} <= posts
            for y in (6,42):
                for x in (6,42):
                    assert 256 < heights[y*49+x] < 280, 'Collision must stop at the coal bed'
            assert all(x!=4 and y!=4 for x,y in posts), 'Blocked heart approach'
        else:
            assert pos == len(data)
    with (fx/'heart-pbr.ktx2').open('rb') as stream:
        header = stream.read(104)
        assert struct.unpack_from('<6I',header,12) == (37,1,512,512,0,3)
        stream.seek(struct.unpack_from('<Q',header,80)[0])
        for channel in ('base','normal','orm'):
            packed = Image.frombytes('RGBA',(512,512),stream.read(1048576))
            with Image.open(art/'pbr'/f'heart-{channel}.png') as original:
                assert packed.convert('RGB').tobytes() == original.tobytes()
        with Image.open(art/'pbr/heart-emission.png') as emission:
            assert packed.getchannel('A').tobytes() == emission.getchannel('R').tobytes()
        assert not stream.read()


check_materials()
check_heart(new)
check_heart(root/'out/corridor/vault/fxdata')
print('Verified the Heart kit, animation loop and winding at both scales, surface grid, approaches and PBR channels in both previews.')
assert (new/'corridor-v2.flag').exists()
assert not any((d/'corridor-v2.flag').exists() for d in (old,base))
for filename in ('wall-albedo.png','wall-albedo.ktx2','wall-panels.dat','walltorch.dat','wall-meshes.dat','dungeon-heart.dat'):
    assert digest(base/filename) == digest(old/filename)
    assert not (base/filename).samefile(new/filename)
assert digest(new/'walltorch.dat') == digest(mesh/'lantern.dat')
before, after = sections(old/'wall-panels.dat'), sections(new/'wall-panels.dat')
assert before[72:-1] == after[72:-1]
# Red fabric is swatch 12. Glass is 14. Only their respective props use them.
assert digest(new/'corridor-sign.dat') == digest(mesh/'wayfinder.dat')
assert 12 in swatches((new/'corridor-sign.dat').read_bytes()[8:])
assert 14 in swatches((new/'walltorch.dat').read_bytes()[8:])
assert all(swatches(section,2).isdisjoint({12,14}) for section in after[:72])
assert swatches(after[-1]).isdisjoint({12,14})
assert b''.join(after[:72]) == (mesh/'walls.bin').read_bytes()
assert after[-1] == (mesh/'pier.bin').read_bytes()
check_rail(after[-1])
with (old/'wall-albedo.ktx2').open('rb') as a, (new/'wall-albedo.ktx2').open('rb') as b:
    header = a.read(104)
    assert b.read(104) == header
    start = struct.unpack_from('<Q',header,80)[0]
    a.seek(start)
    b.seek(start)
    changed = {i for i in range(1,143) if a.read(1048576) != b.read(1048576)}
    assert changed == set(range(7,22)) | {62,66}, changed
    assert not a.read() and not b.read()
for file in (old.parent/'levels/nexus_sandbox').glob('map30000.*'):
    assert digest(file) == digest(new.parent/'levels/nexus_sandbox'/file.name)
print('Verified matching maps, untouched baseline, 17 changed layers, 7 PBR sets, six panels, rail clearance and continuity, pier, separate flag and emissive lantern.')
