#!/bin/sh
# host tests: timing to the sample, every kit voice sane, screens rendered to build/tests/*.png
# Every step fails the run on its own (no && chains, which `set -e` ignores).
# SAN=1 builds everything with ASan + UBSan instead of -O2.
set -eu
root=$(cd "$(dirname "$0")/.." && pwd); out=$root/build/tests; mkdir -p "$out"; cd "$root"
WARN="-Wall -Wextra -Werror -Wno-unused-function"
if [ "${SAN:-0}" = 1 ]; then OPT="-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer"
else OPT="-O2"; fi
ENG="src/engine.c src/fx3p.c"; UI="src/ui.c"
build() { name=$1; shift; cc $OPT $WARN -o "$out/$name" "$@" -lm; }
check() { msg=$1; shift; if "$@"; then echo "$msg"; else echo "FAIL: $msg"; exit 1; fi; }

build timing -DMOL_TEST tests/timing.c $ENG; "$out/timing"
build solo tests/solo.c $ENG
for t in 0 1 2 3 4 5 6 7; do "$out/solo" $t "$out/s$t.raw"; done
python3 - "$out" <<'PY'
import sys, numpy as np
out = sys.argv[1]; bad = 0
for t in range(8):
    x = np.fromfile(f"{out}/s{t}.raw", dtype=np.float32); pk = np.abs(x).max()
    ok = np.isfinite(x).all() and 0.1 < pk < 0.99 and abs(x.mean()) < 0.01 and np.abs(x[-2000:]).max() < 1e-3
    print(f"voice {t}: peak {pk:.2f} {'ok' if ok else 'FAIL'}"); bad += not ok
sys.exit(bad)
PY
build cond -DMOL_TEST tests/cond.c $ENG; "$out/cond"
build link -DMOL_TEST tests/link.c $ENG; "$out/link"
build kits tests/kits.c $ENG;              check "kits: every voice ok" sh -c "'$out/kits' > '$out/kits.txt'"
build midi tests/midi.c $ENG;              check "midi + click ok"      sh -c "'$out/midi' > '$out/midi.txt'"
build bass tests/bass.c $ENG;              check "303 ok"               sh -c "'$out/bass' > '$out/bass.txt'"
build perf tests/perf.c $ENG;              check "song + perf ok"       sh -c "'$out/perf' > '$out/perf.txt'"
build clip tests/clip.c $ENG;              check "clips ok"             sh -c "'$out/clip' > '$out/clip.txt'"
build color tests/color.c $ENG;            check "COLOR ok"             sh -c "'$out/color' > '$out/color.txt'"
build hexdrums tests/hexdrums.c $ENG;      check "MOLB: drive, PP2, M.RST, CLK8, pause ok" sh -c "'$out/hexdrums' > '$out/hexdrums.txt'"
build tier1 -DMOL_TEST tests/tier1.c $ENG;  check "MOLC tier 1: LOCK / KILL, TUNE.Q, EUCLID, repeats, FX.DCK, actions ok" sh -c "'$out/tier1' > '$out/tier1.txt'"
build tier2 -DMOL_TEST tests/tier2.c $ENG;  check "MOLC tier 2: AUTO FILL, SMOOTH, GROOVE, BRAIN, DRNK / SKIP / CONV, RMP / LK12 ok" sh -c "'$out/tier2' > '$out/tier2.txt'"
build tier3 -DMOL_TEST tests/tier3.c $ENG;  check "MOLD tier 3: Scenes A/B, Punch-In FX, Arp, Chaos, ACCEL/DECEL/OCT, 303 smooth ok" sh -c "'$out/tier3' > '$out/tier3.txt'"
build seq -DMOL_TEST tests/seq.c $ENG;     check "sequencer ok"         sh -c "'$out/seq' > '$out/seq.txt'"
build p1 tests/p1.c $ENG;                  check "phase 1 sound ok"     sh -c "'$out/p1' > '$out/p1.txt'"
build efx tests/efx.c $ENG;                check "effects ok"           sh -c "'$out/efx' > '$out/efx.txt'"
build tape tests/tape.c $ENG;              check "tape varispeed, live faders, master filter ok" sh -c "'$out/tape' > '$out/tape.txt'"
build struct -DMOL_TEST tests/struct.c $ENG; check "structures, mods, 22 effects, input ok" sh -c "'$out/struct' > '$out/struct.txt'"
build sess tests/sess.c $UI $ENG;          check "sessions ok"          sh -c "'$out/sess' > '$out/sess.txt'"
build migrate tests/migrate.c $ENG; "$out/migrate"
build fx tests/fx.c $ENG; "$out/fx"
build render tests/render.c $ENG; "$out/render" "$out/groove.wav"
build shots tests/shots.c $UI $ENG
if [ "${SAN:-0}" != 1 ]; then
	for s in snd snd2 cfg osc flt mod amp efx mix func plock stephold mute pad4d browse recguard subpage kits song clips xy punch scene tier3ui link menu menuload lib picker pads sleep wake tap steps32 rate32 initpat note4d roll4d recpad ctrlall color initsess paint pause bus rst lockstep gen shape caexcl feel brain; do
		"$out/shots" "$out/$s.ppm" $s
		python3 -c "from PIL import Image; Image.open('$out/$s.ppm').save('$out/$s.png')"
	done
fi
# MPC-style recording: REC + timing correct (1/16 full, 1/16 at 50%, 1/8)
"$out/shots" "$out/rec.ppm" rec > "$out/rec.txt"
check "recording + TC ok" sh -c "grep -q 'step 4 vel 127 nudge 0' '$out/rec.txt' && grep -q 'step 9 vel 8 nudge 2' '$out/rec.txt' && grep -q 'step 12 vel 16 nudge 0' '$out/rec.txt'"
echo "all tests passed"
