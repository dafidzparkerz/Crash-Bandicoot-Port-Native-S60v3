#!/bin/bash
# where.sh <program> : names for the addresses of a CRASH report on standard input
~/Android/Sdk/ndk/28.2.13676358/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-symbolizer -e $1 --output-style=GNU -f $(grep -A1 CRASH | tr ' ' '\n' | grep -E '^[0-9a-f]{5,8}$' | sed 's/^/0x/') | paste - - | grep -v '^??' | head -${2:-12}
