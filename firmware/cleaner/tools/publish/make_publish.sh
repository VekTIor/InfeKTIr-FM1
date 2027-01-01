#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# make_publish.sh PROJECT OUT: InfeKTIr-FM1's repository files (what goes on GitHub) from the project folder PROJECT
# (the original's tree with firmware/cleaner as worked on, infektir-build/ with the installer page as built) into the
# folder OUT (files there of the same name are replaced). Left out: private data, work archives, the original's site
# and installers, build outputs.
set -e
P=$1; O=$2; HERE=$(cd "$(dirname "$0")" && pwd)
[ -d "$P/firmware/cleaner" ] && [ -n "$O" ] || { echo "make_publish.sh PROJECT OUT"; exit 1; }
V=$(sed -n 's/^#define HYB_VERSION "\(1\.0\.[0-9]*\)".*/\1/p' "$P/firmware/cleaner/fm1/app.h" | head -1)
mkdir -p "$O/downloads" "$O/docs/img"
cp "$P/LICENSE" "$P/LICENSE-ADDITIONAL-PERMISSION.md" "$P/README-SOURCE.md" "$O/"; : > "$O/.nojekyll"
cp -r "$P/LICENSES" "$O/"; cp -r "$P/downloads/LICENSES" "$O/downloads/"
cp "$P/downloads/infekt-fm1-1.26.0-fm1-base-src.tar.gz" "$P/downloads/CREDITS.txt" "$O/downloads/"
cp "$P/infektir-build/infektir-fm1.html" "$O/index.html"
cp "$P/infektir-build/InfeKTIr-FM1-User-Guide.pdf" "$O/"      # (tools/guide)
cp "$P/infektir-build/live.html" "$O/live.html"      # (the Live tab: fm1/build_live.sh)
cp "$P/infektir-build/screens/home-ti.png" "$O/docs/img/screen-home.png"
cp "$P/firmware/cleaner/tools/splash/boot_logo_infektir2_crop.png" "$O/docs/img/logo.png"
( cd "$P" && find firmware -type d \( -name build -o -name __pycache__ \) -prune -o -type f -print ) |
    grep -v -E "fm1/build_infekti\.sh$|tools/bench/|tools/web/fm1-bench\.html$|docs/infekti-fm1-plan\.md$|boot_logo_infektior|\.pyc$" |
    while IFS= read -r f; do mkdir -p "$O/$(dirname "$f")"; cp "$P/$f" "$O/$f"; done
sed "s/@VERSION@/$V/" "$HERE/README.md" > "$O/README.md"
sed "s/@VERSION@/$V/" "$HERE/SOURCE.txt" > "$O/downloads/SOURCE.txt"
cp "$HERE/fmhub.json" "$O/fmhub.json"; cp "$HERE/gitignore" "$O/.gitignore"
mkdir -p "$O/demo"; cp "$HERE/demo-README.md" "$O/demo/README.md"
echo "made     $O  (InfeKTIr-FM1 $V, $(find "$O" -type f | wc -l) files)"
