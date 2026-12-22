#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
mkdir -p out/corridor/tavern-qa
export ALSOFT_DRIVERS=null SDL_AUDIODRIVER=dummy
# Some Blender 5.2 packages ship a 2.5 profile with a 2.4 OCIO reader.
# Keep the compatibility copy and LUT paths local to this build.
cm=/usr/share/blender/5.2/datafiles/colormanagement
if [ -z "${OCIO:-}" ] && [ -r "$cm/config.ocio" ]; then
    blender -b --factory-startup --disable-autoexec -noaudio -t 2 >out/corridor/tavern-qa/colour.log 2>&1
    if grep -q 'minor version 5 .*Maximum minor version is 4' out/corridor/tavern-qa/colour.log; then
        export OCIO="$PWD/out/corridor/tavern-qa/config.ocio"
        sed -e 's/^ocio_profile_version: 2.5$/ocio_profile_version: 2.4/' \
            -e "s|^search_path: .*|search_path: \"$cm/icc:$cm/luts:$cm/filmic\"|" "$cm/config.ocio" >"$OCIO"
    fi
fi
log=out/corridor/tavern-qa
blender -b --factory-startup --disable-autoexec -noaudio -t 5 --python-exit-code 1 \
    --python-expr "import runpy; runpy.run_path('tools/tavern/materials.py')" >$log/materials.log 2>&1 || { tail -18 $log/materials.log; exit 1; }
# PhotoCraft keeps an editable document for each conventional colour map.
# The flattened result replaces the generated base colour in the PBR set.
mkdir -p art/tavern/textures
finish() {
    photocraft-cli run "art/tavern/pbr/$1-base.png" --no-gpu \
        --cmd filter.sharpen.unsharpMask --params "{\"amount\":$2,\"radius\":1.2,\"threshold\":3}" \
        --cmd layer.newAdjustmentLayer.vibrance --params "{\"vibrance\":$3,\"saturation\":$4,\"name\":\"$5\"}" \
        --out "art/tavern/textures/$1.pcraft" >>$log/photocraft.log 2>&1
    photocraft-cli convert "art/tavern/textures/$1.pcraft" "art/tavern/pbr/$1-base.png" >>$log/photocraft.log 2>&1
}
: >$log/photocraft.log
for set in herringbone sill barley; do finish $set 50 12 4 'Herringbone oak, copper sill and barley inset'; done
finish tavernkit 46 16 5 'Oak, copper, brass, brick and green cloth'
blender -b --factory-startup --disable-autoexec -noaudio -t 5 --python-exit-code 1 -P tools/tavern/model.py >$log/blender.log 2>&1 || { tail -18 $log/blender.log; exit 1; }
