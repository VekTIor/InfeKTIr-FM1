#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# build_live.sh OUT.html: InfeKTIr-FM1 as built for the FM-1 (build_infektir.sh TI_DEFS), for the browser: the site's Live tab
# (emcc, or zig's clang from "pip install ziglang")
set -e
HERE=$(cd "$(dirname "$0")" && pwd); OUT=$1; [ -n "$OUT" ] || { echo "build_live.sh OUT.html"; exit 1; }
export FM1_BASE=${FM1_BASE:-$(cd "$HERE/../.." && pwd)/fm1-base}
D=$(sed -n 's/^TI_DEFS="\(.*\)"/\1/p' "$HERE/build_infektir.sh"); CF=
for d in $D; do CF="$CF --cflag=$d"; done
python3 "$HERE/make_engine.py" >/dev/null
command -v emcc >/dev/null 2>&1 || { T=$(mktemp -d); cp "$HERE/../tools/web/emcc_zig.py" "$T/emcc"; chmod +x "$T/emcc"; PATH="$T:$PATH"; }
(cd "$FM1_BASE" && EMCC_CFLAGS="$D -DAPP_WEB '-DRING_PUBLISH()=do{}while(0)'" python3 "$HERE/build_variant.py" --name INFEKTIR $CF -- "$HERE" --web --no-ble 2>&1 | grep -E "error|^emu  |did not")
python3 "$HERE/../tools/web/make_live_page.py" "$HERE/build/emu" "$HERE/../tools/web/infekt-fm1.html" "$OUT"
