#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# build_s3.sh [host|test|web|all]: the S3 variant, for the computer and the browser (default: all).
#
# The S3 variant is the app as a board with an ESP32-S3's memory can hold it (512 KB of RAM, 8 MB of PSRAM, 16 MB of
# flash: docs/s3-port.md), without what the FM-1's memory made the Bluetooth build give up:
#   two parts AND Bluetooth                      -DHYB_MULTI (as build_multi_ble.sh)
#   REVERB FULL's float ring, FX > SHIMMER       -DHYB_RV_BITS=32 (the USB build's; no memory lent from Bluetooth:
#     with Bluetooth on                            no HYB_RV_LEND, HYB_RT_SPARE)
#   GLO > AUDIO > OSC (the CLEAN oscillators)    -DSY_OSC_CLEAN=1
#   the hat's tables in the image                no HYB_HAT_EXT;  no HYB_BANK_PACK, HYB_RV_PACK, HYB_LFOW_PACK
# There is no firmware for an ESP32-S3 here yet (no platform layer for it): this builds the same app against fm1-base's
# simulated FM-1, which is how the variant is run and tested until a board exists.
#   host   the host simulator with the test commands (tools/perf/host/mk.sh) -> $HOST_M/h/fm1t/build/host/infekt-s3_host
#   test   the host regression scripts against it (tools/perf/host/tests/run.sh)
#   web    the browser emulator (fm1-base tools/build.py --web) -> build/emu/, and as one file: emulator-s3.html in
#          the repository's top folder (tools/web/make_s3_page.py), with the page's patch loader (web.c,
#          web/emu/app_worklet.js, web/emu/s3_patches.js: a .syx or .mid file's singles into the edit buffer or a
#          user bank). Needs emcc (Emscripten); without it, zig's clang
#          stands in if Python has the ziglang package (pip install ziglang; tools/web/emcc_zig.py)
#   FM1_BASE  fm1-base's checkout (default: fm1-base beside cleaner/);  HOST_M  the host build's scratch folder
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../.." && pwd)
FM1_BASE=${FM1_BASE:-$ROOT/fm1-base}
HOST_M=${HOST_M:-${TMPDIR:-/tmp}/infekt-s3}
export FM1_BASE HOST_M
S3_DEFS="-DHYB_MULTI -DHYB_RV_BITS=32 -DSY_OSC_CLEAN=1 -DSY_TI_HS -DSY_TI_F1 -DSY_TI_RV -DSY_TI_WT -DSY_TI_DMIX -DSY_TI_UNI -DSY_TI_KNEE -DSY_TI_FB -DSY_TI_TD -DSY_TI_DS -DSY_TI_CHR -DSY_TI_CH2 -DSY_TI_X -DUI_TI_LOOK -DVC6_GAIN=0 -DSY_TI_RDC -DSY_TI_SDC"
WHAT=${1:-all}
H="$HOST_M/h/fm1t/build/host/infekt-s3_host"
python3 "$HERE/make_engine.py" >/dev/null

if [ "$WHAT" = host ] || [ "$WHAT" = test ] || [ "$WHAT" = all ]; then
    mkdir -p "$HOST_M"
    ln -sfn "$ROOT/build" "$HOST_M/build"      # (fm1.toml names the engine as ../../build/cleaner_ble/engine)
    CF="--name INFEKT-S3"
    for d in $S3_DEFS; do CF="$CF --cflag=$d"; done
    (cd "$HERE/../tools/perf/host" && PATH="$PWD:$PATH" HOST_CFLAGS="$CF" sh mk.sh | grep -E "error|^host " || true)
    [ -x "$H" ] || { echo "build_s3: the host simulator did not build" >&2; exit 1; }
fi
if [ "$WHAT" = test ] || [ "$WHAT" = all ]; then
    R=$(BANKS=5 sh "$HERE/../tools/perf/host/tests/run.sh" "$H" || true)   # (SY_TI_X: five banks, app.c UB_BANKS)
    echo "$R" | grep -v "^  ok" || true
    if echo "$R" | grep -q "^FAIL"; then echo "build_s3: host scripts failed" >&2; exit 1; fi
    echo "tests    $(echo "$R" | grep -c "^  ok") host scripts pass"
fi
if [ "$WHAT" = web ] || [ "$WHAT" = all ]; then
    if ! command -v emcc >/dev/null 2>&1; then
        python3 -c "import ziglang" 2>/dev/null || { echo "build_s3: no emcc and no ziglang (pip install ziglang)" >&2; exit 1; }
        T=$(mktemp -d); cp "$HERE/../tools/web/emcc_zig.py" "$T/emcc"; chmod +x "$T/emcc"; PATH="$T:$PATH"
        echo "emcc     zig's clang stands in (tools/web/emcc_zig.py)"
    fi
    (cd "$FM1_BASE" && EMCC_CFLAGS="$S3_DEFS -DAPP_WEB '-DRING_PUBLISH()=do{}while(0)'" \
        python3 "$HERE/build_variant.py" --name INFEKT-S3 -- "$HERE" --web 2>&1 | grep -E "error|^emu  |did not")
    [ -f "$HERE/build/emu/app.wasm" ] || { echo "build_s3: the emulator did not build" >&2; exit 1; }
    python3 "$HERE/../tools/web/make_s3_page.py" "$HERE/build/emu" "$ROOT/../emulator-s3.html" \
        --title "InfeKt-FM1, S3 variant, in the browser" \
        --bankcore "$HERE/../tools/web/infekt-fm1.html" --part "$HERE/web/emu/s3_patches.js" \
        --theme "$HERE/web/emu/s3_theme.css"
fi
