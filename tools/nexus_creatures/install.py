"""Stage a verified base roster in the local build and packaging directories."""
from datetime import datetime
import shutil
import sys
from pathlib import Path

from roster import BUILD, MODELS, PACK, ROOT
from verify import verify

sys.path.insert(0, str(ROOT / 'tools'))
from convert_world_textures_ktx2 import convert


def install():
    backup = BUILD / 'previous' / datetime.now().strftime('%Y%m%d-%H%M%S')
    sources = PACK / 'fxdata/models'
    for code in MODELS:
        verify(code)
        convert(sources / (code + '.png'), terrain=False)
    for relative in ('config', 'out/stock-run'):
        target = ROOT / relative / 'fxdata/models'
        target.mkdir(exist_ok=True, parents=True)
        saved = backup / relative
        saved.mkdir(exist_ok=False, parents=True)
        for code in MODELS:
            for ext in ('knm', 'png', 'ktx2'):
                if relative == 'config' and ext == 'png':
                    continue
                dest = target / (code + '.' + ext)
                if dest.exists():
                    shutil.copy2(dest, saved / dest.name)
                tmp = dest.with_suffix(dest.suffix + '.part')
                shutil.copy2(sources / dest.name, tmp)
                tmp.replace(dest)
                assert dest.read_bytes() == (sources / dest.name).read_bytes()
    print('Previous models saved in', backup)


if __name__ == '__main__':
    install()
