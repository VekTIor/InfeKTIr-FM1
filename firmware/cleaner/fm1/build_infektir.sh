#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# build_infektir.sh: InfeKTIr-FM1 for the FM-1 as it is (USB, no Bluetooth: build_usb.sh's build) with the parts of the
# bigger model that fit its memory: the HyperSaw, the distortion's further types, the Character types, Envelope 3 and
# 4 with the matrix's further sources and destinations (five banks: app.c UB_BANKS), the chorus types, the output's
# knee, the distortion's mix, unison through the analog filter modes; the light screen themes (ui.c UI_TI_LOOK). Not in it (memory): its reverb, the table
# oscillators, the filter bank, the tape delay (build_s3.sh has them).
#   ram_kb 68: 4 KB of the RAM the app does not use to the pool, which the voices' and the part's new state fill
# The package: build/infektir-fm1-usb.fwsc.  FM1_BASE, JIELI_TOOLCHAIN, AC79_SDK as build_usb.sh
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
FM1_BASE=${FM1_BASE:-$(cd "$HERE/../.." && pwd)/fm1-base}
JIELI_TOOLCHAIN=${JIELI_TOOLCHAIN:-$HOME/.jieli/toolchain}
AC79_SDK=${AC79_SDK:-/root/fw-AC79_AIoT_SDK}
export JIELI_TOOLCHAIN AC79_SDK
TI_DEFS="-DHYB_MULTI -DHYB_RV_BITS=16 -DSY_OSC_CLEAN=0 -DSY_TI_HS -DSY_TI_DS -DSY_TI_CHR -DSY_TI_X -DSY_TI_CH2 -DSY_TI_KNEE -DSY_TI_DMIX -DSY_TI_UNI -DUI_TI_LOOK -DINFEKTIR -DSY_TI_WTL -DSY_TI_F1 -DSY_CH_N=1024 -DSY_TI_FB -DFBK_N=1024 -DSY_TI_RV -DSY_TI_TD -DSY_TI_TD16"
CF=
for d in $TI_DEFS; do CF="$CF --cflag=$d"; done
python3 "$HERE/make_engine.py" >/dev/null
cd "$FM1_BASE"
python3 "$HERE/build_variant.py" --name infektir --set ram_text_kb=92 --set ram_kb=68 --set usb_product=InfeKTIr-FM1 $CF -- "$HERE" --no-ble "$@"
python3 "$HERE/stack_check.py" "$HERE/build/infektir-usb.dis"
cp "$HERE/build/infektir-usb.fwsc" "$HERE/build/infektir-fm1-usb.fwsc"
echo "copied   $HERE/build/infektir-fm1-usb.fwsc"
