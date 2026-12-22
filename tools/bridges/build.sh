#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
mkdir -p out/corridor/bridges-qa
export ALSOFT_DRIVERS=null SDL_AUDIODRIVER=dummy
# Some Blender 5.2 packages ship a 2.5 profile with a 2.4 OCIO reader.
# Keep the compatibility copy and LUT paths local to this build.
cm=/usr/share/blender/5.2/datafiles/colormanagement
if [ -z "${OCIO:-}" ] && [ -r "$cm/config.ocio" ]; then
    blender -b --factory-startup --disable-autoexec -noaudio -t 2 >out/corridor/bridges-qa/colour.log 2>&1
    if grep -q 'minor version 5 .*Maximum minor version is 4' out/corridor/bridges-qa/colour.log; then
        export OCIO="$PWD/out/corridor/bridges-qa/config.ocio"
        sed -e 's/^ocio_profile_version: 2.5$/ocio_profile_version: 2.4/' \
            -e "s|^search_path: .*|search_path: \"$cm/icc:$cm/luts:$cm/filmic\"|" "$cm/config.ocio" >"$OCIO"
    fi
fi
log=out/corridor/bridges-qa
blender -b --factory-startup --disable-autoexec -noaudio -t 5 --python-exit-code 1 \
    --python-expr "import runpy; runpy.run_path('tools/bridges/materials.py')" >$log/materials.log 2>&1 || { tail -18 $log/materials.log; exit 1; }
# PhotoCraft keeps an editable document for each conventional colour map.
# The flattened result replaces the generated base colour in the PBR set.
mkdir -p art/bridges/textures
finish() {
    photocraft-cli run "art/bridges/pbr/$1-base.png" --no-gpu \
        --cmd filter.sharpen.unsharpMask --params "{\"amount\":$2,\"radius\":1.2,\"threshold\":3}" \
        --cmd layer.newAdjustmentLayer.vibrance --params "{\"vibrance\":$3,\"saturation\":$4,\"name\":\"$5\"}" \
        --out "art/bridges/textures/$1.pcraft" >>$log/photocraft.log 2>&1
    photocraft-cli convert "art/bridges/textures/$1.pcraft" "art/bridges/pbr/$1-base.png" >>$log/photocraft.log 2>&1
}
: >$log/photocraft.log
for set in planks beam junction; do finish $set 60 12 3 'Damp oak, iron spikes and brass pins'; done
for set in voussoir joint keystone; do finish $set 56 9 2 'Heat-crazed basalt and tempered steel'; done
finish fittings 48 16 5 'Oak, hemp, iron, brass and ember glass'
blender -b --factory-startup --disable-autoexec -noaudio -t 5 --python-exit-code 1 -P tools/bridges/model.py >$log/blender.log 2>&1 || { tail -18 $log/blender.log; exit 1; }
