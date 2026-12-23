#!/bin/bash
# trace.sh: build/tracepc = the test program that prints the scripts of objects of type TT for TN pictures from TF on
cd "$(dirname "$(readlink -f "$0")")/.."; B=~/Android/Sdk/ndk/28.2.13676358/toolchains/llvm/prebuilt/linux-x86_64/bin
bash pc/mk.sh; cp build/gsrc/gool.c build/tmp/gool.keep; python3 -I pc/gooltrace.patch.py; mkdir -p build/tmp
$B/i686-linux-android21-clang -std=gnu17 -fms-extensions -D_WIN32 -Dkill=game_kill -fno-builtin -O1 -g -fno-strict-aliasing -fwrapv -Isrc -Ibuild/gsrc -Isrc/shim -w -c build/gsrc/gool.c -o build/tmp/gool_t.o; cp -p build/tmp/gool.keep build/gsrc/gool.c
$B/i686-linux-android21-clang -static $(ls build/obj/*.o | grep -v '/gool.o\|pc_test') build/tmp/gool_t.o -o build/tracepc
