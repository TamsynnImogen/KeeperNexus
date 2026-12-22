"""Creature code, display name and rest height in map units."""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
BUILD = ROOT / 'out/nexus36'
PACK = Path.home() / 'Documents/Dungeon Keeper/Keeper Nexus - Sprite Creatures'
MODELS = {
    'imp': ('Imp', 300),
    'bug': ('Beetle', 120),
    'fly': ('Fly', 320),
    'troll': ('Troll', 400),
    'skeleton': ('Skeleton', 560),
    'vampire': ('Vampire', 645),
    'sorceror': ('Warlock', 645),
    'wizard': ('Wizard', 590),
    'monk': ('Monk', 590),
    'dwarfa': ('Dwarf', 415),
    'tunneller': ('Tunneller', 390),
    'knight': ('Knight', 645),
    'thief': ('Thief', 665),
    'giant': ('Giant', 760),
    'horny': ('Horned Reaper', 680),
    'fairy': ('Fairy', 645),
    'archer': ('Archer', 625),
    'avatar': ('Avatar', 690),
    'dark_mistress': ('Dark Mistress', 690),
    'bile_demon': ('Bile_Demon', 470),
    'barbarian': ('Barbarian', 715),
    'witch': ('Witch', 610),
    'samurai': ('Samurai', 630),
    'orc': ('Orc', 530),
    'spider': ('Spider', 260),
    'hell_hound': ('Hell_Hound', 330),
    'demonspawn': ('Demon_Spawn', 260),
    'dragon': ('Dragon', 850),
    'ghost': ('Ghost', 400),
    'tentacle': ('Tentacle', 360),
    'druid': ('Druid', 645),
    'time_mage': ('Time_Mage', 610),
    'bird': ('Bird', 200),
    'spiderling': ('Spiderling', 180),
    'maiden': ('Maiden_Of_The_Nest', 470),
    'floating_spirit': ('Floating_Spirit', 150),
}
