#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 J0KERPACK
# mk.sh [multi|mble|mble-lent]: the host simulator from a copy of the app with test commands (multi: the USB build's
# two parts; mble: the Bluetooth build with two parts, as build_multi_ble.sh makes it; it boots with Bluetooth on as saved, its memory lent after GLO > BLUETOOTH OFF, a save and a
# reboot; mble-lent: that build booted with Bluetooth off, as a test build's HYB_TEST_BT_OFF, its REVERB FULL as
# shipped as the other builds' (RVQ_HALF_DEF 0): the shimmer's scripts run there, 1.04)
# HYB_ROOT: the checkout to build from (default: the folder that holds cleaner/), HOST_M: the scratch folder
# (default scratchpad/seqb; its h/fm1t is replaced), HOST_CFLAGS: more --cflag=... (e.g. --cflag=-DHYB_NO_HAT)
# The firmware has no factory banks (app.c): tests/run.sh runs the "nofactory" scripts
R=${HYB_ROOT:-$(cd "$(dirname "$0")/../../../.." && pwd)}
M=${HOST_M:-/tmp/infekt/seqb}
KC=${HOST_KC:-hcc}
rm -rf $M/h/fm1t; mkdir -p $M/h/fm1t; cd $R/cleaner/fm1
cp app.c app.h bankstore.c ui.c waves.c splash.c splash_logo.h splash_logo_infektir.h remote.c patchx.c bench.c sq_simple.inc sq_simple_a.inc bench.h bench_big.inc bench_tab.inc bench_tab_s.inc init_patch.h fm1.toml words.tsv $M/h/fm1t/
ln -s $R/cleaner/fm1/hat $M/h/fm1t/hat
NB=; [ "$1" = multi ] && NB=--no-ble
B="tools/build.py"
MB="--name CLEANER-MBLE --cflag=-DHYB_MULTI --cflag=-DHYB_BANK_PACK --cflag=-DHYB_RV_PACK --cflag=-DHYB_ARP_PACK --cflag=-DHYB_RV_LEND --cflag=-DHYB_LFOW_PACK --cflag=-DHYB_RT_SPARE --cflag=-DSY_OSC_CLEAN=0 --cflag=-DHYB_HAT_EXT"
[ "$1" = mble ] && B="$R/cleaner/fm1/build_variant.py $MB $HOST_CFLAGS --"
[ "$1" = mble-lent ] && B="$R/cleaner/fm1/build_variant.py $MB --cflag=-DHYB_TEST_BT_OFF --cflag=-DRVQ_HALF_DEF=0 $HOST_CFLAGS --"
[ "$1" = multi ] && [ -n "$HOST_CFLAGS" ] && B="$R/cleaner/fm1/build_variant.py --cflag=-DHYB_MULTI --cflag=-DHYB_RV_BITS=32 --cflag=-DSY_OSC_CLEAN=0 $HOST_CFLAGS --"
[ -z "$1" ] && [ -n "$HOST_CFLAGS" ] && B="$R/cleaner/fm1/build_variant.py $HOST_CFLAGS --"
cd ${FM1_BASE:-$R/fm1-base} && CC=$KC python3 $B $M/h/fm1t --host $NB 2>&1 | grep -E "error|^host|warning" 
ls -la $M/h/fm1t/build/host/*_host 2>/dev/null | tail -1
