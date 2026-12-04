"""Assemble an enabled-local Keeper Nexus mod from the exported creatures."""

import argparse
import json
from pathlib import Path
import re
import shutil
import zipfile


ROOT = Path(__file__).resolve().parents[1]
MANIFEST = Path(__file__).with_name("wfto_creatures.json")


def code_for(entry):
    return "WFTO_" + entry["name"].upper().replace(" ", "_")


def cfg_value(text, key):
    return re.search(rf"^{key}\s*=\s*(.+)$", text, re.MULTILINE)[1].strip()


def replace(text, key, value):
    replacement, count = re.subn(rf"^{key}\s*=.*$", f"{key} = {value}", text, count=1, flags=re.MULTILINE)
    if count != 1:
        raise ValueError(f"missing {key}")
    return replacement


def configure(entry, source):
    code = code_for(entry)
    properties = cfg_value(source, "Properties").split()
    discard = {"EVIL", "SPECIAL_DIGGER", "FLYING", "BEAST"}
    properties = [prop for prop in properties if prop not in discard]
    # The Beast Den draws and houses beasts only, so its recruits are beasts and no one else is.
    if entry.get("room") == "BEAST_DEN":
        properties.append("BEAST")
    if entry["role"] != "hero":
        properties.append("EVIL")
    if entry["motion"] in ("fly", "hover"):
        properties.append("FLYING")
    summons = entry["role"] in ("summon", "titan")
    if summons:
        properties.extend(("NO_RESURRECT", "NO_TRANSFER"))
    jobs = entry.get("jobs", "").split()
    powers = entry["powers"].split()
    levels = " ".join(str(level) for level in (1, 2, 4, 7)[:len(powers)])
    size = entry["height"]
    ranged_powers = {"GRENADE", "MISSILE", "FIRE_ARROW", "FIREBALL", "FIRE_BOMB", "DRAIN",
                     "FLAME_BREATH", "LIGHTNING", "HAILSTORM"}
    values = {
        "NameTextID": code + "_NAME", "LairObject": code + "_LAIR",
        "Health": entry["health"], "HealRequirement": 0 if summons else entry["health"] * 2 // 3,
        "HealThreshold": entry["health"] * 3 // 4, "Strength": entry["strength"], "BaseSpeed": entry["speed"],
        "Pay": entry["pay"], "HurtByLava": 0 if entry.get("lava", False) else 2,
        "Properties": " ".join(dict.fromkeys(properties)),
        "Size": f"{min(size // 2, 200)} {size}", "ThingSize": f"{min(size // 2, 200)} {size}",
        "ShotOrigin": f"0 0 {size // 2}", "EyeHeight": size * 3 // 4, "HungerRate": 0 if summons else cfg_value(source, "HungerRate"),
        "LairSize": 0 if summons else max(1, int(cfg_value(source, "LairSize"))),
        "AttackPreference": "RANGED" if entry["motion"] not in ("beast", "heavy") and ranged_powers.intersection(powers) else "MELEE",
        "EntranceRoom": entry.get("room", "NULL") + " NULL NULL",
        "RoomSlabsRequired": str(entry.get("slabs", 0)) + " 0 0",
        "Powers": " ".join(powers), "PowersLevelRequired": levels, "GrowUp": "0 NULL 0",
        "SleepExperience": "HARD 0",
        "PrimaryJobs": " ".join(jobs[:1]), "SecondaryJobs": " ".join(jobs[1:]),
        "QuerySymbol": code + "_PORTRAIT",
        "HandSymbol": code + "_ICON",
    }
    # Jobs should be usable by recruits regardless of their sprite donor.
    if "ALCHEMY" in jobs:
        values.update(ResearchValue=3)
    if "MANUFACTURE" in jobs:
        values.update(ManufactureValue=4)
    if re.search(r"^TransparencyFlags\s*=", source, re.MULTILINE):
        values.update(TransparencyFlags=0)
    for key, value in values.items():
        source = replace(source, key, value)
    before, remaining = source.split("[sprites]", 1)
    next_block = re.search(r"^\[", remaining, re.MULTILINE)
    sprites = remaining[:next_block.start()] if next_block else remaining
    after = remaining[next_block.start():] if next_block else ""
    sprite_map = {
        "Stand": "STAND", "Ambulate": "WALK", "Drag": "WALK", "Attack": "ATTACK",
        "CastSpell": "ATTACK", "RangedAttack": "ATTACK", "Dig": "ATTACK", "Smoke": "STAND",
        "Relax": "STAND", "PrettyDance": "ATTACK", "GotHit": "HIT", "PowerGrab": "GRAB",
        "GotSlapped": "HIT", "Celebrate": "ATTACK", "Sleep": "CORPSE", "EatChicken": "ATTACK",
        "Torture": "HIT", "Scream": "HIT", "DropDead": "FALL", "DeadSplat": "CORPSE",
        "Roar": "ATTACK", "Piss": "STAND",
    }
    lines = sprites.splitlines()
    present = set()
    for idx, line in enumerate(lines):
        key, sep, _ = line.partition("=")
        key = key.strip()
        if sep and key in sprite_map:
            present.add(key)
            lines[idx] = f"{key} = {code}_{sprite_map[key]}"
    for key in sprite_map:
        if key not in present:
            lines.append(f"{key} = {code}_{sprite_map[key]}")
    return before + "[sprites]" + "\n".join(lines).rstrip() + "\n\n" + after


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--export", required=True, type=Path)
    parser.add_argument("--out", required=True, type=Path)
    args = parser.parse_args()
    entries = json.loads(MANIFEST.read_text())
    data = args.out / "fxdata"
    models = data / "models"
    creatures = args.out / "creatrs"
    for directory in (models, creatures):
        directory.mkdir(parents=True, exist_ok=True)
    (data / "creature.cfg").write_text(
        "; Append the War for the Overworld roster after previously registered creatures.\n[common]\nCreaturesAppend = "
        + " ".join(map(code_for, entries)) + "\n")
    objects = (ROOT / "config/fxdata/objects.cfg").read_text()
    lairs, strings = ["[common]\n"], []
    for number, entry in enumerate(entries, start=1200):
        code = code_for(entry)
        source = (ROOT / "config/creatrs" / (entry["base"] + ".cfg")).read_text()
        lair_name = cfg_value(source, "LairObject")
        lair = next(block for block in objects.split("\n[object") if f"Name = {lair_name}\n" in block)
        lair = lair.split("]\n", 1)[1]
        lair = replace(lair, "Name", code + "_LAIR")
        lair = replace(lair, "RelatedCreature", code)
        lairs.append(f"[object{number}]\n" + lair.rstrip() + "\n")
        strings.append(f"[{code}_NAME]\nENG = {json.dumps(entry['name'])}\n")
        (creatures / (code.lower() + ".cfg")).write_text(configure(entry, source))
        for extension in (".knm", ".png"):
            shutil.copyfile(args.export / (code.lower() + extension), models / (code.lower() + extension))
    (data / "objects.cfg").write_text("\n".join(lairs))
    (data / "translation.toml").write_text("\n".join(strings))
    # The engine accepts each sprite archive once. Keep the names unique and fixed across files.
    for entry in entries:
        code = code_for(entry).lower()
        file = args.export / (code + ".zip")
        with zipfile.ZipFile(file) as sprites:
            assert sprites.testzip() is None
        shutil.copyfile(file, data / file.name)


if __name__ == "__main__":
    main()
