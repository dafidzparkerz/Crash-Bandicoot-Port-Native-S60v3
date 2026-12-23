#!/bin/bash
# build_symbian.sh [e6]: dist/Crash_S60v3.sisx, or with e6 dist/Crash_E6_640x480.sisx (Symbian^3, full screen, touch launcher) = the program alone. The game data goes to the memory card as a folder: tools/card.sh
# Machine paths can be put in ./local.env: SYMBIAN_ENV (script that sets EPOCROOT and PATH), SIGNKEY (.cer/.key without extension)
set -e; cd "$(dirname "$0")"; R=$(pwd); [ -f local.env ] && . ./local.env; . "${SYMBIAN_ENV:-$HOME/symbian/env.sh}"; E=${EPOCROOT%/}/epoc32; mkdir -p build dist symbian/sis
OUT=Crash_S60v3; MAP=crash; IDS=; if [ "$1" = e6 ]; then OUT=Crash_E6_640x480; MAP=crash_e6; IDS=$'\n[0x1028315F], 0, 0, 0, {"S60ProductID"}\n[0x20022E6D], 0, 0, 0, {"Symbian^3ProductID"}'; M=symbian/group/crash.mmp; cp $M build/mmp.keep; trap "cp $R/build/mmp.keep $R/symbian/group/crash.mmp" EXIT; sed -i 's/ scdv.lib//' $M; echo 'MACRO           E6' >> $M; fi
bash pc/arm.sh; O=build/arm
mkdir -p $E/release/armv5/urel; rm -f $E/release/armv5/urel/crashcore.lib; arm-none-symbianelf-ar rcs $E/release/armv5/urel/crashcore.lib $O/core.o
rm -f $E/release/gcce/urel/crash.exe; (cd symbian/group; bldmake bldfiles; abld clean gcce urel; abld build gcce urel) > build/symbian.log 2>&1 || true
grep -iE "error|undefined ref|multiple def" build/symbian.log | head -40 || true; [ -f $E/release/gcce/urel/crash.exe ] || { tail -30 build/symbian.log; exit 1; }
cp $E/release/gcce/urel/crash.exe.map dist/$MAP.map
cat > symbian/sis/crashbandicoot.pkg <<P
&EN
#{"Crash Bandicoot"},(0xE0A7B00D),1,0,0
%{"Port"}
:"Port"
[0x101F7961], 0, 0, 0, {"S60ProductID"}$IDS
"$E/release/gcce/urel/crash.exe" - "!:\\sys\\bin\\crash.exe"
"$E/data/z/resource/apps/crash.rsc" - "!:\\resource\\apps\\crash.rsc"
"$E/data/z/resource/apps/crash_aif.mbm" - "!:\\resource\\apps\\crash_aif.mbm"
"$E/data/z/private/10003a3f/apps/crash_reg.rsc" - "!:\\private\\10003a3f\\import\\apps\\crash_reg.rsc"
"$R/symbian/data/ui0.bin" - "!:\\data\\crash\\ui0.bin"
"$R/symbian/data/ui1.bin" - "!:\\data\\crash\\ui1.bin"
P
cd symbian/sis; K=${SIGNKEY:?put SIGNKEY=<path of the .cer/.key without extension> in local.env}; makesis crashbandicoot.pkg crashbandicoot.sis; signsis crashbandicoot.sis $R/dist/$OUT.sisx $K.cer $K.key; rm -f crashbandicoot.sis; ls -l $R/dist/*.sisx
