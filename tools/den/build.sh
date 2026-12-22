#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
mkdir -p out/corridor/den-qa
export ALSOFT_DRIVERS=null SDL_AUDIODRIVER=dummy
# Some Blender 5.2 packages ship a 2.5 profile with a 2.4 OCIO reader.
# Keep the compatibility copy and LUT paths local to this build.
cm=/usr/share/blender/5.2/datafiles/colormanagement
if [ -z "${OCIO:-}" ] && [ -r "$cm/config.ocio" ]; then
    blender -b --factory-startup --disable-autoexec -noaudio -t 2 >out/corridor/den-qa/colour.log 2>&1
    if grep -q 'minor version 5 .*Maximum minor version is 4' out/corridor/den-qa/colour.log; then
        export OCIO="$PWD/out/corridor/den-qa/config.ocio"
        sed -e 's/^ocio_profile_version: 2.5$/ocio_profile_version: 2.4/' \
            -e "s|^search_path: .*|search_path: \"$cm/icc:$cm/luts:$cm/filmic\"|" "$cm/config.ocio" >"$OCIO"
    fi
fi
log=out/corridor/den-qa
blender -b --factory-startup --disable-autoexec -noaudio -t 5 --python-exit-code 1 \
    --python-expr "import runpy; runpy.run_path('tools/den/materials.py')" >$log/materials.log 2>&1 || { tail -18 $log/materials.log; exit 1; }
# PhotoCraft keeps an editable document for each conventional colour map.
# The flattened result replaces the generated base colour in the PBR set.
mkdir -p art/den/textures
finish() {
    photocraft-cli run "art/den/pbr/$1-base.png" --no-gpu \
        --cmd filter.sharpen.unsharpMask --params "{\"amount\":$2,\"radius\":1.2,\"threshold\":3}" \
        --cmd layer.newAdjustmentLayer.vibrance --params "{\"vibrance\":$3,\"saturation\":$4,\"name\":\"$5\"}" \
        --out "art/den/textures/$1.pcraft" >>$log/photocraft.log 2>&1
    photocraft-cli convert "art/den/textures/$1.pcraft" "art/den/pbr/$1-base.png" >>$log/photocraft.log 2>&1
}
: >$log/photocraft.log
for set in dirt logedge hollow; do finish $set 50 12 4 'Den dirt, log edge and moss'; done
finish denkit 46 14 4 'Basalt, timber, ivory and fur'
blender -b --factory-startup --disable-autoexec -noaudio -t 5 --python-exit-code 1 -P tools/den/model.py >$log/blender.log 2>&1 || { tail -18 $log/blender.log; exit 1; }
