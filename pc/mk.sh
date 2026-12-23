#!/bin/bash
# builds the test program (build/crashpc, or build/$OUT from pc/$MAIN.c) as a static 32 bit Linux program with the NDK's compiler; only changed units, in parallel
cd "$(dirname "$(readlink -f "$0")")/.."; . pc/units.sh; B=~/Android/Sdk/ndk/28.2.13676358/toolchains/llvm/prebuilt/linux-x86_64/bin; O=${ODIR:-build/obj}; mkdir -p $O
CC="$B/i686-linux-android21-clang -std=gnu17 -fms-extensions -D_WIN32 -Dkill=game_kill -fno-builtin ${OPT:--O1 -g} -fno-strict-aliasing -fwrapv $DEFS -Isrc -Ibuild/gsrc -Isrc/shim -w -ferror-limit=30"
one() { o=$O/$(oname $1); G=; isgame $1 && G="-include src/state_sec.h"; case $1 in pc/*) ;; *) G="$G -Dmalloc=c_malloc -Dcalloc=c_calloc -Dfree=c_free -Drealloc=c_realloc";; esac; if stale $1 $o || [ src/state_sec.h -nt $o.o ]; then $CC $G -MMD -c $1 -o $o.o || { rm -f $o.o; exit 1; }; fi; }
M=${MAIN:-main}; L=; for f in $U pc/$M.c pc/files.c; do one $f & p="$p $!"; L="$L $O/$(oname $f).o"; done; for i in $p; do wait $i || exit 1; done
echo "const unsigned g_buildId = 0x$(ls $L | grep -v "pc_" | buildid);" > $O/id.c; $CC -c $O/id.c -o $O/id.o; L="$L $O/id.o"
$B/i686-linux-android21-clang -static ${LD} $L -o build/${OUT:-crashpc}
