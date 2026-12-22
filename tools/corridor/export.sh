#!/bin/bash
set -eu
cd "$(dirname "$0")/../.."
mkdir -p out/corridor
env PULSE_SERVER=unix:/nonexistent ALSOFT_DRIVERS=null SDL_AUDIODRIVER=dummy blender -b --factory-startup --disable-autoexec -noaudio -t 4 art/corridor/Corridor.blend --python-exit-code 1 -P tools/corridor/export.py
