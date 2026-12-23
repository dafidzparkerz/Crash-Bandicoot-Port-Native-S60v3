#!/bin/bash
# card.sh: dist/card/Data/crash = the folder for the phone's memory card (hard links to build/data). Own disc only: never publish it
set -e; cd "$(dirname "$0")/.."; S=build/data; D=dist/card/Data/crash; [ -f $S/s0000019.nsf ] || { echo "first: tools/extract.py <disc.bin> build/data"; exit 1; }
mkdir -p $D; for f in $S/s*.ns?; do ln -f $f $D/; done; du -sh dist/card; ls $D | wc -l
