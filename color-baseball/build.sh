#!/bin/sh
# Recompila COLOR-BASEBALL MC-1000 (TLOAD gaming e BASIC LOAD+RUN).
set -e
cd "$(dirname "$0")"
if [ -x ../freeway-mc1000/tools/z88dk/bin/zcc ]; then
    Z88DK_HOME="$PWD/../freeway-mc1000/tools/z88dk"
    PATH="$Z88DK_HOME/bin:$PATH"
    ZCCCFG="$Z88DK_HOME/lib/config"
    export Z88DK_HOME PATH ZCCCFG
fi
zcc +mc1000 -subtype=gaming -create-app -m -O3 -Cz--audio -Cz--fast -o color-baseball src/color-baseball.c
cp color-baseball color-baseball.bin
zcc +mc1000 -create-app -m -O3 -Cz--audio -Cz--fast -o color-baseball-basic src/color-baseball.c
cp color-baseball-basic color-baseball-basic.bin
ls -lh color-baseball.bin color-baseball.cas color-baseball.wav color-baseball-basic.bin color-baseball-basic.cas color-baseball-basic.wav
