#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
mkdir -p out/corridor/barracks-qa
export ALSOFT_DRIVERS=null SDL_AUDIODRIVER=dummy
# Some Blender 5.2 packages ship a 2.5 profile with a 2.4 OCIO reader.
# Keep the compatibility copy and LUT paths local to this build.
cm=/usr/share/blender/5.2/datafiles/colormanagement
if [ -z "${OCIO:-}" ] && [ -r "$cm/config.ocio" ]; then
    blender -b --factory-startup --disable-autoexec -noaudio -t 2 >out/corridor/barracks-qa/colour.log 2>&1
    if grep -q 'minor version 5 .*Maximum minor version is 4' out/corridor/barracks-qa/colour.log; then
        export OCIO="$PWD/out/corridor/barracks-qa/config.ocio"
        sed -e 's/^ocio_profile_version: 2.5$/ocio_profile_version: 2.4/' \
            -e "s|^search_path: .*|search_path: \"$cm/icc:$cm/luts:$cm/filmic\"|" "$cm/config.ocio" >"$OCIO"
    fi
fi
log=out/corridor/barracks-qa
blender -b --factory-startup --disable-autoexec -noaudio -t 5 --python-exit-code 1 \
    --python-expr "import runpy; runpy.run_path('tools/barracks/materials.py')" >$log/materials.log 2>&1 || { tail -18 $log/materials.log; exit 1; }
# PhotoCraft keeps an editable document for each conventional colour map.
# The flattened result replaces the generated base colour in the PBR set.
mkdir -p art/barracks/textures
finish() {
    photocraft-cli run "art/barracks/pbr/$1-base.png" --no-gpu \
        --cmd filter.sharpen.unsharpMask --params "{\"amount\":$2,\"radius\":1.2,\"threshold\":3}" \
        --cmd layer.newAdjustmentLayer.vibrance --params "{\"vibrance\":$3,\"saturation\":$4,\"name\":\"$5\"}" \
        --out "art/barracks/textures/$1.pcraft" >>$log/photocraft.log 2>&1
    photocraft-cli convert "art/barracks/textures/$1.pcraft" "art/barracks/pbr/$1-base.png" >>$log/photocraft.log 2>&1
}
: >$log/photocraft.log
finish slate 58 10 2 'Midnight basalt flags'
finish parade 62 14 4 'Birch boards and brass chevrons'
finish sunburst 66 12 3 'Steel star and crossed brass spears'
finish armoury 48 16 5 'Ochre cloth, brass and owner lacquer'
blender -b --factory-startup --disable-autoexec -noaudio -t 5 --python-exit-code 1 -P tools/barracks/model.py >$log/blender.log 2>&1 || { tail -18 $log/blender.log; exit 1; }
