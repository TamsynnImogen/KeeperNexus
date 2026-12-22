#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
mkdir -p out/corridor/graveyard-qa
export ALSOFT_DRIVERS=null SDL_AUDIODRIVER=dummy
# Some Blender 5.2 packages ship a 2.5 profile with a 2.4 OCIO reader.
# Keep the compatibility copy and LUT paths local to this build.
cm=/usr/share/blender/5.2/datafiles/colormanagement
if [ -z "${OCIO:-}" ] && [ -r "$cm/config.ocio" ]; then
    blender -b --factory-startup --disable-autoexec -noaudio -t 2 >out/corridor/graveyard-qa/colour.log 2>&1
    if grep -q 'minor version 5 .*Maximum minor version is 4' out/corridor/graveyard-qa/colour.log; then
        export OCIO="$PWD/out/corridor/graveyard-qa/config.ocio"
        sed -e 's/^ocio_profile_version: 2.5$/ocio_profile_version: 2.4/' \
            -e "s|^search_path: .*|search_path: \"$cm/icc:$cm/luts:$cm/filmic\"|" "$cm/config.ocio" >"$OCIO"
    fi
fi
blender -b --factory-startup --disable-autoexec -noaudio -t 5 --python-exit-code 1 -P tools/graveyard/model.py >out/corridor/graveyard-qa/blender.log 2>&1 || { tail -18 out/corridor/graveyard-qa/blender.log; exit 1; }
