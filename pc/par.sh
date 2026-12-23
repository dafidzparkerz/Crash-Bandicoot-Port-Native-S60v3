#!/bin/bash
# par.sh <program> <script> <levels...> : the levels side by side, output in build/a<level>/log
cd "$(dirname "$(readlink -f "$0")")/.."; P=$1; S=$2; shift 2
for l in $*; do (mkdir -p build/a$l; OUT=$P LEV=$l bash pc/run.sh $S build/a$l > build/a$l/log 2>&1; grep -q end: build/a$l/log || echo "$l no end: $(grep -a 'CRASH\|missing' build/a$l/log)") & while [ $(jobs -r | wc -l) -ge 7 ]; do wait -n; done; done; wait
