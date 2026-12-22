"""Pack the static alcove, table and floor trim components."""
import runpy
from pathlib import Path

root=Path(__file__).resolve().parents[2]
export=runpy.run_path(str(root/'tools/room_static.py'))['export']
export(root/'art/lair/mesh/nexus-lair.dat', b'KNLAIR01',
       ('Moon alcove','Curtain arch','Stone jamb','Lantern table','Inlaid border'), 192*1024)
