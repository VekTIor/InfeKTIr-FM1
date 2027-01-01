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
TI_DEFS="-DHYB_MULTI -DHYB_RV_BITS=16 -DSY_OSC_CLEAN=0 -DSY_TI_HS -DSY_TI_DS -DSY_TI_CHR -DSY_TI_X -DSY_TI_CH2 -DSY_TI_KNEE -DSY_TI_DMIX -DSY_TI_UNI -DUI_TI_LOOK -DINFEKTIR -DSY_TI_WTL -DSY_ROM_WAVES -DSY_TI_F1 -DSY_CH_N=1024 -DSY_TI_FB -DFBK_N=1024 -DSY_TI_RV -DSY_TI_TD -DSY_TI_TD16 -DSY_TI_RDC -DSY_TI_SDC -DVC6_GAIN=0 -DSY_TI_TDR -DSQ_SIMPLE -DHOME_NEW -DSY_NO_IN -DSY_TK_PLAIN"
CF=
for d in $TI_DEFS; do CF="$CF --cflag=$d"; done
python3 "$HERE/make_engine.py" >/dev/null
# (1.0.21) the platform's TRS MIDI reader from InfeKt-FM1 1.32.2 (a ring overrun's recovery, the poll inside the render
# too), as a patch on the platform's 1.26.0 source (downloads/): put in once
grep -q FM1B_TRS_POLL_ALWAYS "$FM1_BASE/device/unity.c" || patch -s -p1 -d "$FM1_BASE" < "$HERE/fm1-base-trs.patch"
# (1.0.25) the update loader's screen (the logo, a light bar) and the white keys as its progress, put in once
[ -f "$FM1_BASE/bsp/loader/ldr_keys.c" ] || patch -s -p1 -d "$FM1_BASE" < "$HERE/fm1-base-loader.patch"
# (1.0.27) those lights go on through the checks and the reads too: no column left lit for a sector's time, no flashes
grep -q OTA_STEP "$FM1_BASE/bsp/chip/ota.c" || patch -s -p1 -d "$FM1_BASE" < "$HERE/fm1-base-lights.patch"
# (1.0.27: no drums: the package without the hi-hat's samples; their files stay)
mkdir -p "$HERE/build"; TOML="$HERE/fm1.toml"; cp "$TOML" "$HERE/build/fm1.toml.keep"
trap 'cp "$HERE/build/fm1.toml.keep" "$TOML"' EXIT
grep -v "^xdata0 = \|^gen = .*mk_ext" "$HERE/build/fm1.toml.keep" > "$TOML"
cd "$FM1_BASE"
# the package's identity: InfeKTIr-FM1's own prefix (the firmware hub's table: no other firmware's begins so) and the
# version of app.h (HYB_VERSION under INFEKTIR), as a release build: FM-1_2005 + XXYYZZ (1.0.10: FM-1_2005010010)
REL=$(sed -n 's/^#define HYB_VERSION "\(1\.0\.[0-9]*\)".*/\1/p' "$HERE/app.h" | head -1)
[ -n "$REL" ] || { echo "no version in app.h"; exit 1; }
python3 "$HERE/build_variant.py" --name infektir --set ram_text_kb=92 --set ram_kb=68 --set usb_product=InfeKTIr-FM1 --set id_prefix=FM-1_2005 $CF -- "$HERE" --no-ble --release "$REL" "$@"
python3 "$HERE/stack_check.py" "$HERE/build/infektir-usb.dis"
cp "$HERE/build/infektir-usb-$REL.fwsc" "$HERE/build/infektir-fm1-usb.fwsc"
echo "copied   $HERE/build/infektir-fm1-usb.fwsc"
