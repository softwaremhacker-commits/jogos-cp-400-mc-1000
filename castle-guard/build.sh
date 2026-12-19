#!/bin/sh
# Recompila CASTLE-GUARD MC-1000 (TLOAD gaming e BASIC LOAD+RUN).
set -e
cd "$(dirname "$0")"
if [ -x ../freeway-mc1000/tools/z88dk/bin/zcc ]; then
    Z88DK_HOME="$PWD/../freeway-mc1000/tools/z88dk"
    PATH="$Z88DK_HOME/bin:$PATH"
    ZCCCFG="$Z88DK_HOME/lib/config"
    export Z88DK_HOME PATH ZCCCFG
fi
zcc +mc1000 -subtype=gaming -create-app -m -O3 -Cz--audio -Cz--fast -o castle-guard src/castle-guard.c
cp castle-guard castle-guard.bin
zcc +mc1000 -create-app -m -O3 -Cz--audio -Cz--fast -o castle-guard-basic src/castle-guard.c
cp castle-guard-basic castle-guard-basic.bin
ls -lh castle-guard.bin castle-guard.cas castle-guard.wav castle-guard-basic.bin castle-guard-basic.cas castle-guard-basic.wav
