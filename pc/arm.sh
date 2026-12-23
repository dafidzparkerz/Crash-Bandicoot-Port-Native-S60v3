#!/bin/bash
# the phone's code: build/arm/*.o (all but t_*.o go into the program), build/arm/port.elf + build/arun for the emulator; only changed units, in parallel
cd "$(dirname "$(readlink -f "$0")")/.."; O=build/arm; mkdir -p $O; . pc/units.sh
p=; for f in $U src/libc.c src/div.c src/mem.c src/show.c pc/stub.c; do b=$O/$(oname $f); case $f in *pc/stub.c) b=$O/t_stub;; esac; if stale $f $b || [ tools/armcc.sh -nt $b.o ] || [ src/state_sec.h -nt $b.o ]; then (G=; isgame $f && G="-include src/state_sec.h"; tools/armcc.sh $f $b.o $G || { rm -f $b.o; exit 1; }) & p="$p $!"; fi; while [ $(jobs -r | wc -l) -ge 8 ]; do sleep .05; done; done; for i in $p; do wait $i || exit 1; done
D=~/tools/recomp-venv/lib/python3.10/site-packages/unicorn; [ build/arun -nt pc/run.c ] || gcc -O2 -w -I$D/include pc/run.c -o build/arun $D/lib/libunicorn.so.2 -Wl,-rpath,$D/lib || exit 1
. ~/symbian/env.sh; for f in $U; do if isgame $f; then x=$(arm-none-symbianelf-size -A $O/$(oname $f).o | awk '($1==".data"||$1==".bss"||$1=="COMMON")&&$2>0{print $1,$2}'); [ -z "$x" ] || { echo "$f: variables outside the save state: $x"; exit 1; }; fi; done
echo "const unsigned g_buildId = 0x$(ls $O/*.o | grep -v '/t_\|/core.o\|/id.o' | buildid);" > $O/id.c; tools/armcc.sh $O/id.c $O/id.o || exit 1
. ~/symbian/env.sh; arm-none-symbianelf-ld -r -T src/state.ld -o $O/core.o $(ls $O/*.o | grep -v '/t_\|/core.o') || exit 1          # one object, so that the game's variables lie together
arm-none-symbianelf-ld -Ttext ${TEXT:-0x10010000} ${DATA:+-Tdata $DATA} -e t_main --no-undefined -o ${ELF:-$O/port.elf} $O/core.o $(ls $O/t_*.o) $(arm-none-symbianelf-gcc -print-libgcc-file-name)
