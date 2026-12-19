#!/bin/sh
# Recompila BUSTOUT MC-1000 (TLOAD gaming e BASIC LOAD+RUN).
set -e
cd "$(dirname "$0")"
if [ -x ../freeway-mc1000/tools/z88dk/bin/zcc ]; then
    Z88DK_HOME="$PWD/../freeway-mc1000/tools/z88dk"
    PATH="$Z88DK_HOME/bin:$PATH"
    ZCCCFG="$Z88DK_HOME/lib/config"
    export Z88DK_HOME PATH ZCCCFG
fi
zcc +mc1000 -subtype=gaming -create-app -m -O3 -Cz--audio -Cz--fast -o bustout src/bustout.c
cp bustout bustout.bin
zcc +mc1000 -create-app -m -O3 -Cz--audio -Cz--fast -o bustout-basic src/bustout.c
cp bustout-basic bustout-basic.bin
ls -lh bustout.bin bustout.cas bustout.wav bustout-basic.bin bustout-basic.cas bustout-basic.wav
