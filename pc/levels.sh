#!/bin/bash
# levels.sh <script> : every level for a while, two pictures each -> build/lv.png and what went wrong
cd "$(dirname "$(readlink -f "$0")")/.."; rm -rf build/lv; mkdir -p build/lv
L=$(ls build/data/*.nsd | sed 's/.*0\(..\)\.nsd/\1/'); one() { mkdir -p build/lv/$1; LEV=$1 bash pc/run.sh $2 build/lv/$1 > build/lv/$1/log 2>&1; echo "rc $?" >> build/lv/$1/log; for k in build/lv/$1/*.ppm; do mv $k build/lv/$1-$(basename $k); done; }
for l in $L; do one $l $1 & while [ $(jobs -r | wc -l) -ge 6 ]; do wait -n; done; done; wait
for l in $L; do grep -q 'rc 0' build/lv/$l/log && ! grep -q 'mark\|missing' build/lv/$l/log || echo "$l: $(grep -v shot build/lv/$l/log | cut -c1-120 | tail -3 | tr '\n' '|')"; done
python3 pc/sheet.py build/lv.png 6 build/lv/*.ppm
