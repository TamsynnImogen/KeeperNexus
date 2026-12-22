"""Create new sources from the sprite studies, then run Blender with an empty scene."""
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import subprocess
import sys

from roster import BUILD,MODELS
from people import PEOPLE,person


def build(code):
    if code in PEOPLE:
        model=person(code)
    else:
        from beasts import beast
        model=beast(code)
    model.save()
    with (BUILD/'fresh'/f'{code}.log').open('w') as log:
        proc=subprocess.run(['blender','-b','-t','2','--factory-startup','--python-exit-code','1','-P',
                             Path(__file__).with_name('assemble.py'),'--',code],stdout=log,stderr=subprocess.STDOUT,
                            env=dict(os.environ,OPENBLAS_NUM_THREADS='1',ALSOFT_DRIVERS='null',
                                     SDL_AUDIO_DRIVER='dummy',PULSE_SERVER='unix:/dev/null'))
    print('Result',code,proc.returncode,flush=True)
    return proc.returncode


if __name__=='__main__':
    (BUILD/'fresh').mkdir(exist_ok=True,parents=True)
    with ThreadPoolExecutor(3) as pool:
        sys.exit(max(pool.map(build,sys.argv[1:] or MODELS)))
