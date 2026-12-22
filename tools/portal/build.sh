#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
mkdir -p out/corridor/rift
env ALSOFT_DRIVERS=null SDL_AUDIODRIVER=dummy blender -b --factory-startup --disable-autoexec -noaudio -t 5 --python-exit-code 1 -P tools/portal/model.py >out/corridor/rift/blender.log 2>&1 || { tail -18 out/corridor/rift/blender.log; exit 1; }
