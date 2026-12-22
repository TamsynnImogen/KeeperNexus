"""Decode the local game sprite bank and KeeperFX additions for colour and timing."""
import io
import json
import re
import struct
import zipfile

import numpy as np
from PIL import Image, ImageDraw

from roster import BUILD, MODELS, ROOT

GAME = ROOT / 'out/stock-run'
DATA = GAME / 'data'
table = (DATA / 'creature.tab').read_bytes()
pixels = (DATA / 'creature.jty').read_bytes()
palette = np.frombuffer((DATA / 'main.pal').read_bytes(), np.uint8).reshape(256, 3) * 4
source = (ROOT / 'src/creature_graphics.c').read_text()
starts = list(map(int, re.findall(r'\d+', source.split('creature_list[CREATURE_FRAMELIST_LENGTH] = {')[1].split('}')[0])))


def decode(idx):
    pos, w, h = struct.unpack_from('<IBB', table, idx * 16)
    out = np.zeros((h, w, 4), np.uint8)
    for row in out:
        x = 0
        while True:
            run = pixels[pos]
            pos += 1
            if run == 0:
                break
            if run >= 128:
                x += 256 - run
            else:
                row[x:x+run, :3] = palette[list(pixels[pos:pos+run])]
                row[x:x+run, 3] = 255
                x += run
                pos += run
    return Image.fromarray(out)


def frames(code, slot):
    if slot.isdigit():
        i = starts[int(slot)]
        n = table[i * 16 + 9]
        return [decode(i + j) for j in range(n)]
    bank = {'bird': 'druid', 'spiderling': 'maiden'}.get(code, code)
    with zipfile.ZipFile(GAME / 'fxdata' / (bank + '.zip')) as archive:
        spec = next(s for s in json.loads(archive.read('sprites.json')) if s['name'] == slot)
        names = {n.lower(): n for n in archive.namelist()}
        return [Image.open(io.BytesIO(archive.read(names[frame['file'].lower()]))).convert('RGBA') for frame in spec['td'][0]]


def main():
    BUILD.mkdir(exist_ok=True, parents=True)
    refs = {}
    sheet = Image.new('RGB', (960, 960), '#292833')
    for idx, code in enumerate(MODELS):
        cfg = (ROOT / 'config/creatrs' / (code + '.cfg')).read_text().split('[sprites]')[1].split('[sounds]')[0]
        slots = dict(re.findall(r'^(\w+)\s*=\s*(\w+)', cfg, re.M))
        walk = frames(code, slots['Ambulate'])
        stand = frames(code, slots['Stand'])[0]
        x, y = idx % 6 * 160, idx // 6 * 160
        pic = stand.copy()
        pic.thumbnail((140, 130), Image.Resampling.NEAREST)
        if max(pic.size) < 66:
            pic = pic.resize((pic.width * 2, pic.height * 2), Image.Resampling.NEAREST)
        sheet.paste(pic, (x + 80 - pic.width // 2, y + 68 - pic.height // 2), pic)
        ImageDraw.Draw(sheet).text((x + 8, y + 138), code)
        samples = np.concatenate([np.asarray(a).reshape(-1, 4) for a in [stand, *walk]])
        samples = samples[samples[:, 3] > 128, :3]
        samples = samples[samples.max(1) > 24]
        swatches = []
        if len(samples):
            quant = Image.fromarray(samples[None]).quantize(16)
            colours = np.array(quant.getpalette()).reshape(-1, 3)
            swatches = [colours[i].tolist() for count, i in sorted(quant.getcolors(), reverse=True)]
        refs[code] = dict(stand=slots['Stand'], walk=slots['Ambulate'], frames=len(walk),
                          heights=[frame.getbbox()[3] - frame.getbbox()[1] if frame.getbbox() else 0 for frame in walk],
                          palette=swatches)
    (BUILD / 'references.json').write_text(json.dumps(refs, indent=2))
    sheet.save(BUILD / 'sprites.png')


if __name__ == '__main__':
    main()


def angles(code, slot, fp=False):
    if slot.isdigit():
        n = int(slot)
        base = starts[n + int(fp and n != 980)]
        steps = table[base * 16 + 9]
        return [decode(base + j*steps) for j in range(5 if table[base*16+8] == 2 else 1)]
    bank = {'bird':'druid', 'spiderling':'maiden'}.get(code,code)
    with zipfile.ZipFile(GAME / 'fxdata' / (bank+'.zip')) as z:
        paths = {p.lower():p for p in z.namelist()}
        sprite = next(s for s in json.loads(z.read('sprites.json')) if s['name'] == slot)
        return [Image.open(io.BytesIO(z.read(paths[angle[0]['file'].lower()]))).convert('RGBA')
                for angle in sprite['fp' if fp else 'td']]


def plates():
    """Make measured modelling sheets in a common coordinate system, plus motion strips."""
    from PIL import ImageFont
    from roster import PACK
    target = PACK / 'References'
    target.mkdir(exist_ok=True, parents=True)
    refs = json.loads((BUILD / 'references.json').read_text())
    font = '/usr/share/fonts/dejavu-sans-fonts/DejaVuSans'
    heading = ImageFont.truetype(font+'-Bold.ttf', 36)
    body = ImageFont.truetype(font+'.ttf', 20)
    for id, (code, (name, height)) in enumerate(MODELS.items(), 1):
        entry = refs[code]
        views = [a.crop(a.getbbox()) for a in angles(code, entry['stand'])]
        stride = frames(code, entry['walk'])
        width, h = views[0].size
        side = views[min(2,len(views)-1)]
        im = Image.new('RGB',(1920,1080),'#181c25')
        draw = ImageDraw.Draw(im)
        draw.text((48,36),name.replace('_',' '),font=heading,fill='#f3dbaa')
        draw.text((1872,58),f'KEEPER NEXUS     /     SPRITE STUDY     {id:02}',anchor='rm',font=body,fill='#c7b48d')
        draw.line((48,103,1872,103),fill='#545566')
        scale = min(432/max(a.height for a in views),333/max(a.width for a in views))
        for j in range(11):
            y = round(616-j*h*scale/10)
            draw.line((58,y,1872,y),fill='#3e414a' if j%5==0 else '#262c36')
            if j%5==0:draw.text((36,y),str(10*j),font=body,anchor='rm',fill='#a9a197')
        for j,a in enumerate(views):
            x = 960 if len(views)==1 else 235+362*j
            draw.line((x,141,x,630),fill='#3f4351')
            b = a.resize((round(scale*a.width),round(scale*a.height)),Image.Resampling.NEAREST)
            im.paste(b,(x-b.width//2,616-b.height),b)
            label = ['Front','Front ¾','Side','Rear ¾','Rear'][j]
            draw.text((x,655),f'{label}    {a.width} × {a.height}',font=body,anchor='mm',fill='#e5dccb')
        for j,c in enumerate(entry['palette']):
            draw.rectangle((50+j*69,709,113+j*69,750),fill=tuple(c))
        draw.text((1872,728),f'{height} map units    /    {len(stride)} movement frames',anchor='rm',font=body,fill='#d4c8ae')
        s = min(200/max(a.height for a in stride), (1780/len(stride))/max(a.width for a in stride))
        for j,a in enumerate(stride):
            x = int(50+(j+.5)*1820/len(stride))
            b=a.resize((round(a.width*s),round(a.height*s)),Image.Resampling.NEAREST)
            im.paste(b,(x-b.width//2,993-b.height),b)
            draw.text((x,1022),f'{j+1:02}',font=body,anchor='mm',fill='#a69a83')
        im.save(target / (code+'.png'))
        entry['width'] = width/h
        entry['depth'] = side.width / side.height
        entry['profile'] = []
        for j in range(20):
            row=[]
            for a in (views[0],side):
                mask=np.array(a)[:,:,3] > 90
                cols=np.where(mask[int((1-(j+.5)/20)*a.height)])[0]
                row.append(round((int(cols[-1]-cols[0])+1)/a.height,4) if len(cols) else 0)
            entry['profile'].append(row)
    (target / 'measurements.json').write_text(json.dumps(refs,indent=2))


if __name__ == '__main__':
    plates()
