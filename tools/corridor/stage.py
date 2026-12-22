"""Assemble two disposable test installs. Never write into the source runtime."""
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools'))
import build_sandbox_map as sandbox
from convert_world_textures_ktx2 import convert

ART = ROOT / 'art/corridor'
OUT = ROOT / 'out/corridor'
BASE = ROOT / 'out/stock-run'


def install_meshes(fx):
    # First 6 panels (3 columns x 4 courses each), 11 unrelated room panels, then pier.
    panels = (BASE / 'fxdata/wall-panels.dat').read_bytes()
    assert panels.startswith(b'KNWPANEL')
    pos = 8
    offsets = [pos]
    for _ in range(17 * 12 + 1):
        vertices, faces, frames = struct.unpack_from('<HHH', panels, pos)
        assert frames == 0 and vertices and faces
        pos += 6 + 10 * vertices + 7 * faces
        offsets.append(pos)
    assert pos == len(panels)
    mesh = ART / 'mesh'
    stream = (panels[:8] + (mesh / 'walls.bin').read_bytes()
              + panels[offsets[72]:offsets[-2]] + (mesh / 'pier.bin').read_bytes())
    assert len(stream) <= 512 * 1024
    (fx / 'wall-panels.dat').write_bytes(stream)
    shutil.copyfile(mesh / 'wayfinder.dat', fx / 'corridor-sign.dat')
    shutil.copyfile(mesh / 'lantern.dat', fx / 'walltorch.dat')


def install_materials(fx):
    def tex(name):
        with Image.open(ART / 'textures' / (name + '.png')) as im:
            assert im.size == (512, 512)
            return im.convert('RGBA')
    # Separate array, never inserted into the legacy material numbering.
    # Each triplet contains sRGB base, tangent-space normal, linear ORM + emission.
    names = ('plain', 'flags', 'edge', 'corner', 'drain', 'metals', 'crown')
    packed = Image.new('RGBA', (512, 512*len(names)*3))
    for i, name in enumerate(names):
        for j, channel in enumerate(('base','normal','orm')):
            with Image.open(ART/'pbr'/f'{name}-{channel}.png') as data:
                assert data.size == (512,512)
                layer = data.convert('RGBA')
            if channel == 'orm':
                layer.putalpha(0)
                if name == 'metals':
                    with Image.open(ART/'pbr/metals-emission.png') as glow:
                        layer.putalpha(glow.getchannel('R'))
            packed.paste(layer, (0, 512*(i*3+j)))
    with tempfile.TemporaryDirectory(dir=fx) as temp:
        source = Path(temp)/'corridor-pbr.png'
        packed.save(source,compress_level=1)
        convert(source,terrain=True)
        source.with_suffix('.ktx2').replace(fx/'corridor-pbr.ktx2')
    atlas = fx / 'wall-albedo.ktx2'
    with atlas.open('r+b') as f:
        header = f.read(104)
        assert header[:12] == b'\xabKTX 20\xbb\r\n\x1a\n'
        assert struct.unpack_from('<6I', header, 12) == (37, 1, 512, 512, 0, 142)
        data, size = struct.unpack_from('<QQ', header, 80)
        assert size == 142*512*512*4 and atlas.stat().st_size == data + size
        # One-based WallTextureLayer values. The other room layers stay intact.
        facing = tex('facing').crop((64, 0, 448, 512)).resize((512, 512))
        pier = tex('pier-side').crop((206, 0, 306, 512)).resize((512, 512))
        metal = tex('metals')
        layers = {n: facing for n in (7, 9, 10, 11, 12, 13)}
        layers.update({8: tex('crown'), 14: pier, 15: tex('pier-top'), 16: tex('plain'),
                       17: tex('drain'), 18: metal, 62: metal, 66: metal})
        for n, image in layers.items():
            f.seek(data + (n-1)*512*512*4)
            f.write(image.tobytes())
    (fx / 'corridor-v2.flag').write_text('Keeper Nexus corridor preview v2\n')


def install_heart(fx):
    heart = ART.parent/'heart'
    packed = Image.new('RGBA', (512, 512*3))
    with Image.open(heart/'pbr/heart-emission.png') as image:
        mask = image.getchannel('R')
    for i, channel in enumerate(('base','normal','orm')):
        with Image.open(heart/'pbr'/f'heart-{channel}.png') as image:
            assert image.size == (512,512)
            layer = image.convert('RGBA')
        if channel == 'orm':
            layer.putalpha(mask)
        packed.paste(layer,(0,512*i))
    with tempfile.TemporaryDirectory(dir=fx) as temp:
        source = Path(temp)/'heart-pbr.png'
        packed.save(source,compress_level=1)
        convert(source,terrain=True)
        source.with_suffix('.ktx2').replace(fx/'heart-pbr.ktx2')
    with Image.open(heart/'textures/heart.png') as image:
        material = image.convert('RGBA')
        assert material.size == (512,512)
    with (fx/'wall-albedo.ktx2').open('r+b') as stream:
        header = stream.read(104)
        start, size = struct.unpack_from('<QQ',header,80)
        assert size == 142*512*512*4
        stream.seek(start+18*512*512*4)
        for index in (19,20,21):
            if index == 21:
                material.putalpha(mask)
            stream.write(material.tobytes())
    for name in ('dungeon-heart.dat','heart-fittings.dat'):
        shutil.copyfile(heart/'mesh'/name,fx/name)
    (fx/'heart-v1.flag').write_text('Keeper Nexus Heart preview v1\n')


def gallery(folder, vault=False):
    # A wide loop with straight runs, inside and outside corners, a T and a crossing.
    standard = sandbox.terrain
    def layout():
        slabs, owners = standard()
        for y in range(34, 51):
            for x in range(34, 51):
                a, b = abs(x - 42), abs(y - 42)
                if max(a, b) <= 2:
                    continue
                if max(a, b) <= 7 and (min(a, b) <= 1 or max(a, b) >= 6):
                    slabs[y][x] = sandbox.CLAIMED
                elif 8 in (a,b) or min(a,b) == 2 or max(a,b) in (3,5):
                    slabs[y][x] = 4
                else:
                    continue
                owners[y][x] = 0
        if vault:
            # Keep the southern and eastern approaches open. Spawn imps clear
            # of the L-shaped wall in this separate showcase map.
            for x in range(40,44):
                slabs[40][x] = 4
            for y in range(41,44):
                slabs[y][40] = 4
        return slabs, owners
    sandbox.terrain = layout
    try:
        for ext, data in sandbox.terrain_files().items():
            (folder / ('map30000.' + ext)).write_bytes(data)
    finally:
        sandbox.terrain = standard
    lamps = [(x,y,side) for x in (36,39,42,45,48) for y,side in [(35,0),(49,1)]]
    lamps += [(x,y,side) for x in (38,42,46) for y,side in [(41,0),(43,1)] if x != 42]
    lamps += [(41,y,2) for y in (38,46)] + [(43,y,3) for y in (38,46)]
    things = sandbox.starting_things().replace('ThingsCount = 9',f'ThingsCount = {9+len(lamps)}')
    if vault:
        for x,y,u,v in [(40,40,39,42),(42,40,42,39),(40,42,41,44)]:
            things=things.replace(f'SubtileX = [{3*x+1}, 128]\nSubtileY = [{3*y+1}, 128]',
                                  f'SubtileX = [{3*u+1}, 128]\nSubtileY = [{3*v+1}, 128]')
    lights = sandbox.lighting().replace('LightsCount = 5',f'LightsCount = {5+len(lamps)}')
    for i, (x,y,side) in enumerate(lamps):
        a,b = [(1,0),(1,2),(0,1),(2,1)][side]
        coords = f'SubtileX = [{3*x+a}, 128]\nSubtileY = [{3*y+b}, 128]\nSubtileZ = [3, 0]\n'
        things += f'\n[thing{i+9}]\nThingType = "Object"\nSubtypeStringID = "TORCH"\nOwnership = 0\n' + coords
        lights += f'\n[light{i+5}]\nLightIntensity = 42\nLightRange = [11, 0]\nParentTile = {y*85+x}\n' + coords
    (folder / 'map30000.tngfx').write_text(things)
    (folder / 'map30000.lgtfx').write_text(lights)


def stage(mode):
    OUT.mkdir(parents=True, exist_ok=True)
    game = OUT / mode
    # Build in a fresh directory. Existing profiles, saves and previous previews are retained.
    with tempfile.TemporaryDirectory(dir=OUT) as temp:
        dest = Path(temp)
        for name in ('campgns','creatrs','data','fxdata','ldata','levels','mods','multiplayer','music','sound'):
            subprocess.run(['cp','-aL','--reflink=auto',BASE/name,dest],check=True)
        cfg = (BASE/'keeperfx.cfg').read_text().replace('CURSOR_EDGE_CAMERA_PANNING=ON','CURSOR_EDGE_CAMERA_PANNING=OFF')
        (dest/'keeperfx.cfg').write_text(cfg)
        gallery(dest/'levels/nexus_sandbox',vault=mode == 'vault')
        if mode in ('originals','vault'):
            install_meshes(dest/'fxdata')
            install_materials(dest/'fxdata')
            install_heart(dest/'fxdata')
        (dest/'.corridor-test').touch()
        if game.exists():
            if game.is_symlink() or not (game/'.corridor-test').is_file():
                raise RuntimeError('Unexpected test directory')
            backup = Path(tempfile.mkdtemp(prefix=mode+'-previous-',dir=OUT))
            game.rename(backup/'runtime')
        dest.rename(game)
        print(game)


if __name__ == '__main__':
    for mode in ('originals','baseline','vault'):
        stage(mode)
