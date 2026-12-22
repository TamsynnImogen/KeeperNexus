"""Isolated Scavenger Room with native jobs and a small recruit pool."""
from pathlib import Path
import shutil
import sys

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root))
from tools.hatchery.stage import BASE, OUT, cx, cy, prepare, install as install_hatchery
from tools.lair.stage import install as install_lair
from tools.library.stage import install as install_library
from tools.training.stage import install as install_training
from tools.prison.stage import install as install_prison
from tools.torture.stage import install as install_torture
from tools.workshop.stage import install as install_workshop
from tools.room_pbr_stage import install_pbr

SCAVENGER = 30
residents = [('HELL_HOUND',-4,-2), ('HELL_HOUND',2,-4), ('HELL_HOUND',4,2), ('HELL_HOUND',-2,4)]
game = OUT/'scavenger'

def install(fx=game/'fxdata'):
    install_pbr(fx,'scavenger')
    shutil.copyfile(root/'art/scavenger/mesh/nexus-scavenger.dat',fx/'nexus-scavenger.dat')

def setup():
    prepare('scavenger', SCAVENGER, residents)
    for kit in (install_hatchery, install_lair, install_library, install_training,
                install_prison, install_torture, install_workshop):
        kit(game/'fxdata')
    # Prebuilt maps skip the slab30 placement pass. Preserve the corner
    # lights and the original internal eye markers as in a player-built room.
    folder = game/'levels/nexus_sandbox'
    path = folder/'map30000.tngfx'
    first = 9+len(residents)
    things = path.read_text().replace(f'ThingsCount = {first}',f'ThingsCount = {first+13}')
    markers = [(dx,dy) for dy in (-1,0,1) for dx in (-1,0,1)]
    markers += [(dx,dy) for dy in (-2,2) for dx in (-2,2)]
    for i,(dx,dy) in enumerate(markers,first):
        x,y = cx+dx,cy+dy
        torch = abs(dx)==2
        things += f"""
[thing{i}]
ThingType = "Object"
SubtypeStringID = "{'TORCH' if torch else 'SCAVENGE_EYE'}"
Ownership = 0
ParentTile = {85*y+x}
SubtileX = [{3*x+1},{128-48*dx if torch else 128}]
SubtileY = [{3*y+1},{128-48*dy if torch else 128}]
SubtileZ = [{3 if torch else 1},0]
"""
    path.write_text(things)
    # Scavenging draws from the creature pool. The sandbox usually puts
    # these six hounds in the Beast Den pit instead.
    script = folder/'map30000.txt'
    script.write_text(script.read_text().replace('ADD_CREATURE_TO_PIT(HELL_HOUND,6)',
                                                  'ADD_CREATURE_TO_POOL(HELL_HOUND,6)'))
    with script.open('a') as level:
        level.write("""
IF(PLAYER0,GAME_TURN >= 2)
    ROOM_AVAILABLE(PLAYER0,SCAVENGER,1,1)
ENDIF
""")
    # Shorten the wait to see a successful call in this gallery only.
    stats = game/'creatrs/hell_hound.cfg'
    stats.write_text(stats.read_text().replace('PrimaryJobs = SEEK_THE_ENEMY','PrimaryJobs = SCAVENGE')
                     .replace('ScavengeRequirement = 22000','ScavengeRequirement = 1200'))

if __name__ == '__main__':
    setup()
    install()
