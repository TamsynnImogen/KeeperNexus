#!/bin/bash
set -eu
cd "$(dirname "$0")/../.."
mkdir -p art/corridor/textures out/corridor
env PULSE_SERVER=unix:/nonexistent ALSOFT_DRIVERS=null SDL_AUDIODRIVER=dummy blender -b --factory-startup --disable-autoexec -noaudio -t 5 --python-exit-code 1 -P tools/corridor/model.py >out/corridor/blender.log 2>&1
for raw in out/corridor/raw/{plain,edge,corner,drain,flags,metals,crown,facing,pier-side,pier-top}.png; do
    stem="art/corridor/textures/$(basename "$raw" .png)"
    photocraft-cli run "$raw" --no-gpu --cmd filter.sharpen.unsharpMask --params '{"amount":70,"radius":1.5,"threshold":2}' \
        --cmd layer.newAdjustmentLayer.vibrance --params '{"vibrance":8,"saturation":-3,"name":"Warm metal and cool stone"}' \
        --out "$stem.pcraft"
    photocraft-cli convert "$stem.pcraft" "$stem.png"
done
