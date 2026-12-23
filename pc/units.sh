# the units: the patched game + ours. sets U
python3 -I tools/patch.py || exit 1
U="$(ls build/gsrc/*.c) build/gsrc/pc/math.c build/gsrc/pc/gfx/soft.c $(ls src/u_*.c)"
oname() { echo $1 | sed 's#build/gsrc/##; s#src/##; s#/#_#g; s#\.c$##'; }
stale() { [ ! -f $2.o ] || [ -n "$ALL" ] || [ $1 -nt $2.o ] || [ -n "$(sed 's/\\$//;s/^[^:]*://' $2.d 2>/dev/null | tr ' ' '\n' | grep . | xargs -r -I{} find {} -newer $2.o 2>/dev/null | head -1)" ]; }
# units whose variables belong to a save state get their own sections
isgame() { case $1 in build/gsrc/*|src/u_card.c|src/u_snd.c) return 0;; esac; return 1; }
buildid() { md5sum $(cat) | md5sum | cut -c1-8; }
