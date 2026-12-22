"""Check the source models and sample every native clip with the game's skin weights."""
import csv
from io import BytesIO
import json
import re
import struct
from pathlib import Path

import numpy as np
from PIL import Image

from roster import MODELS, PACK, ROOT

CLIPS = set('Idle Walk Run Drag Attack RangedAttack CastSpell Custom Dig Smoke Relax PrettyDance Hit Grab '
            'GotSlapped Celebrate Sleep Eat Torture Scream Die Corpse Roar Piss Angry Dying'.split())


def read_model(code):
    data = (PACK / 'fxdata/models' / f'{code}.knm').read_bytes()
    magic, nv, nf, nb, nc, tex = struct.unpack_from('<8s4H32s', data)
    assert magic in (b'KNCRMD01', b'KNCRMD03') and tex.rstrip(b'\0').decode() == code + '.png'
    assert 0 < nb <= 256 and 0 < nc <= 32
    assert Image.open(PACK / 'fxdata/models' / f'{code}.png').size == (1024, 1024)
    detailed = magic == b'KNCRMD03'
    levels = nv if detailed else 1
    assert 1 <= levels <= 3
    start, limit = 48, 131072
    for level in range(levels):
        if detailed:
            nv, nf = struct.unpack_from('<II', data, start)
            start += 8
        assert 0 < nv <= 65535 and 0 < nf <= limit
        limit = nf - 1
        vertices = np.frombuffer(data, '<i2', nv*5, start).reshape(nv, 5)
        weights = np.frombuffer(data, 'u1', nv*8, start+nv*10).reshape(nv, 8)
        assert (weights[:, :4] < nb).all() and (weights[:, 4:].sum(1) == 255).all()
        tris = np.frombuffer(data, '<u2', nf*3, start+nv*18).reshape(nf, 3)
        assert tris.max() < nv
        if level == 0:
            xyz = np.column_stack((vertices[:, :3], np.ones(nv))).astype('f')
            if detailed:
                xyz[:, :3] /= 16
            uv = vertices[:, 3:].view('<u2').astype('f') / 65535
            skin, faces = weights, tris
        start += nv*18 + nf*6 + (nv*5 if detailed else 0)
    offset = start + 20*nc
    animations = {}
    for i in range(nc):
        name, frames, fps, loop = struct.unpack_from('<16sHBB', data, start+20*i)
        name = name.rstrip(b'\0').decode()
        assert frames > 0 and fps == 30 and name not in animations
        poses = np.frombuffer(data, '<f4', frames*nb*12, offset).reshape(frames, nb, 3, 4)
        assert np.isfinite(poses).all()
        animations[name] = poses
        offset += frames*nb*48
    assert offset == len(data) and set(animations) == CLIPS
    return xyz, uv, skin, faces, animations


def pose(mesh, name, t):
    xyz, _, skin, _, clips = mesh
    matrices = clips[name][round(t * (len(clips[name])-1))]
    result = sum(np.einsum('vij,vj->vi', matrices[skin[:, k]], xyz) * skin[:, k+4, None]
                 for k in range(4)) / 255
    return result


def verify(code):
    data = (PACK / 'GLB' / f'{code}.glb').read_bytes()
    assert data[:4] == b'glTF'
    n = struct.unpack_from('<I', data, 12)[0]
    gltf = json.loads(data[20:20+n])
    tris = sum(gltf['accessors'][p['indices']]['count']//3 for m in gltf['meshes'] for p in m['primitives'])
    with (PACK / 'fxdata/models' / f'{code}.knm').open('rb') as native:
        limit = 131072 if native.read(8) == b'KNCRMD03' else 15000
    assert 0 < tris <= limit and len(gltf['skins']) == 1
    assert set(a['name'] for a in gltf['animations']) == CLIPS
    for a in gltf['animations']:
        assert a['channels'] and a['samplers']
    assert gltf['images']
    for image in gltf['images']:
        v = gltf['bufferViews'][image['bufferView']]
        offset = 28+n+v.get('byteOffset', 0)
        with Image.open(BytesIO(data[offset:offset+v['byteLength']])) as im:
            assert im.size == (1024, 1024)
            im.verify()
    mesh = read_model(code)
    xyz, uv, skin, faces, clips = mesh
    height = MODELS[code][1]
    low, high = [], []
    for name in clips:
        samples = np.stack([pose(mesh, name, t) for t in (0, .2, .4, .6, .8, 1)])
        if name != 'Corpse':
            assert np.ptp(samples, axis=0).max() > 0.001, (code, name, 'static')
        assert np.isfinite(samples).all() and np.max(abs(samples)) < 6*height, (code, name)
        low.append((samples[:, :, 2].min()/height, name))
        high.append((samples[:, :, 2].max()/height, name))
    print(code, tris, len(faces), len(xyz), 'min %.2f %s' % min(low), 'max %.2f %s' % max(high), flush=True)
    return (code, tris, len(faces), len(xyz), len(gltf['images']), len(gltf['skins'][0]['joints']), len(clips))


if __name__ == '__main__':
    roster = re.search(r'^Creatures\s*=\s*(.*)', (ROOT / 'config/fxdata/creature.cfg').read_text(), re.M)
    assert set(roster[1].lower().split()) == set(MODELS)
    rows = [verify(code) for code in MODELS]
    with (PACK / 'Roster.csv').open('w', newline='') as output:
        writer = csv.writer(output)
        writer.writerow(['Creature', 'GLB triangles', 'KNM triangles', 'KNM vertices', '1K maps', 'Joints', 'Clips'])
        writer.writerows(rows)
