#!/bin/sh
# hostfm.sh HOSTDIR [extra cflags ...]: the host simulator with the FM-1 build's flags (fm1/build_infektir.sh TI_DEFS)
# (SPDX-License-Identifier: GPL-3.0-only)
W=$(cd "$(dirname "$0")/../../.." && pwd); cd $W/tools/perf/host
export PATH=$HOME/bin:$PATH FM1_BASE=${FM1_BASE:-$W/../fm1-base} HOST_M=$1; shift
python3 $W/fm1/make_engine.py >/dev/null
mkdir -p "$HOST_M"; [ -e "$HOST_M/build" ] || ln -s "$W/../build" "$HOST_M/build"   # (the copy of the app names the engine there)
D=$(sed -n 's/^TI_DEFS="\(.*\)"/\1/p' $W/fm1/build_infektir.sh)
CF="--name INFEKTIR"; for d in $D "$@"; do case $d in -DHYB_MULTI|-DSY_OSC_CLEAN=0) ;; *) CF="$CF --cflag=$d";; esac; done
PATH="$PWD:$PATH" HOST_CFLAGS="$CF" timeout 100 sh mk_lean.sh multi 2>&1 | grep -E " error|undefined" | cut -c1-170 | head -40
ls $HOST_M/h/fm1t/build/host/*_host
