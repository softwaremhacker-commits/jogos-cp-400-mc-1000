#!/bin/sh
# Recompila SHOOTING-GALLERY MC-1000 (TLOAD gaming e BASIC LOAD+RUN).
set -e
cd "$(dirname "$0")"
if [ -x ../freeway-mc1000/tools/z88dk/bin/zcc ]; then
    Z88DK_HOME="$PWD/../freeway-mc1000/tools/z88dk"
    PATH="$Z88DK_HOME/bin:$PATH"
    ZCCCFG="$Z88DK_HOME/lib/config"
    export Z88DK_HOME PATH ZCCCFG
fi
zcc +mc1000 -subtype=gaming -create-app -m -O3 -Cz--audio -Cz--fast -o shooting-gallery src/shooting-gallery.c
cp shooting-gallery shooting-gallery.bin
zcc +mc1000 -create-app -m -O3 -Cz--audio -Cz--fast -o shooting-gallery-basic src/shooting-gallery.c
cp shooting-gallery-basic shooting-gallery-basic.bin
ls -lh shooting-gallery.bin shooting-gallery.cas shooting-gallery.wav shooting-gallery-basic.bin shooting-gallery-basic.cas shooting-gallery-basic.wav
