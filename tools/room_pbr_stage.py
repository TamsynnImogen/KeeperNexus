"""Serialize each room's own PBR triplets into the engine's KTX2 layer order."""
from pathlib import Path
import struct
import tempfile
from PIL import Image
from tools.convert_world_textures_ktx2 import convert

SETS={'casino':('checker','border','wheel','casinokit'),
      'tavern':('herringbone','sill','barley','tavernkit'),
      'spirit':('rhombi','border','moon','spiritkit'),
      'den':('dirt','logedge','hollow','denkit'),
      'arena':('sand','kerb','sun','masonry','colosseum'),
      'alchemy':('tiles','drain','grate','glassworks'),
      'guardpost':('pavers','rampart','eye','watch'),
      'bridges':('planks','beam','junction','voussoir','joint','keystone','fittings'),
      'barracks':('slate','parade','sunburst','armoury'),
      'graveyard':('loam','plot','ledger','masonry'),
      'temple':('malachite','marble','pool','sanctuary'),
      'scavenger':('porphyry','inlay','spiral','resonance'),
      'workshop':('flags','vent','rail','smithy'),
      'torture':('clinker','roundel','lattice','fittings'),
      'prison':('slate','grate','drain','ironwork'),
      'training':('blocks','circle','rail','gear'),
      'library':('slate','windrose','braid','bindings'),
      'lair':('walnut','moonrug','alcove'), 'hatchery':('litter','timber'), 'treasury':('floor','fittings'), 'portal':('portal',)}

def layers(room):
    folder=Path(__file__).resolve().parents[1]/'art'/room/'pbr'
    for name in SETS[room]:
        for channel in ('base','normal','orm'):
            with Image.open(folder/f'{name}-{channel}.png') as src:
                assert src.size==(512,512) and src.mode=='RGB'
                yield src.convert('RGBA')

def install_pbr(fx,room):
    if not (fx.parent/'.corridor-test').is_file():
        raise RuntimeError('Expected isolated preview')
    strip=Image.new('RGBA',(512,512*3*len(SETS[room])))
    for i,layer in enumerate(layers(room)):
        strip.paste(layer,(0,512*i))
    with tempfile.TemporaryDirectory(dir=fx) as d:
        source=Path(d)/f'{room}-pbr.png'
        strip.save(source,compress_level=1)
        convert(source,terrain=True)
        source.with_suffix('.ktx2').replace(fx/f'{room}-pbr.ktx2')

def check_pbr(fx,room):
    raw=(fx/f'{room}-pbr.ktx2').read_bytes()
    count=len(SETS[room])*3
    assert struct.unpack_from('<6I',raw,12)==(37,1,512,512,0,count)
    start,size=struct.unpack_from('<QQ',raw,80)
    assert size==count*512*512*4
    assert raw[start:]==b''.join(layer.tobytes() for layer in layers(room))
