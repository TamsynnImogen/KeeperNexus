#!/bin/bash
set -eu
cd "$(dirname "$0")/../.."
mkdir -p out/corridor/heart
env PULSE_SERVER=unix:/nonexistent ALSOFT_DRIVERS=null SDL_AUDIODRIVER=dummy blender -b --factory-startup --disable-autoexec -noaudio -t 5 --python-exit-code 1 -P tools/heart/model.py >out/corridor/heart/blender.log 2>&1
photocraft-cli run out/corridor/heart/heart.png --no-gpu --cmd filter.sharpen.unsharpMask --params '{"amount":56,"radius":1.1,"threshold":3}' --cmd layer.newAdjustmentLayer.vibrance --params '{"vibrance":7,"saturation":-4,"name":"Ruby and antique brass"}' --out art/heart/textures/heart.pcraft
photocraft-cli convert art/heart/textures/heart.pcraft art/heart/textures/heart.png
