#!/bin/bash
# prof.sh <level hex> [from] [pictures] : cost per picture on the ARM11 model
cd "$(dirname "$(readlink -f "$0")")/.."; f=${2:-220}; mkdir -p build/p$1; LEV=$1 timeout 100 build/arun build/arm/port.elf build/data ${S:-build/sp.txt} build/p$1 $f $((f + ${3:-6})) > build/p$1/log 2>&1; grep -A${TOP:-24} 'pictures:\|STOP' build/p$1/log
