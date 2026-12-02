#!/bin/sh
# host tests: timing to the sample, every kit voice sane, screens rendered to build/tests/*.png
set -e
root=$(cd "$(dirname "$0")/.." && pwd); out=$root/build/tests; mkdir -p "$out"; cd "$root"
cc -O2 -DMOL_TEST -o "$out/timing" tests/timing.c src/engine.c src/fx3p.c -lm && "$out/timing"
cc -O2 -o "$out/solo" tests/solo.c src/engine.c src/fx3p.c -lm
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
cc -O2 -DMOL_TEST -o "$out/cond" tests/cond.c src/engine.c src/fx3p.c -lm && "$out/cond"
cc -O2 -DMOL_TEST -o "$out/link" tests/link.c src/engine.c src/fx3p.c -lm && "$out/link"
cc -O2 -o "$out/kits" tests/kits.c src/engine.c src/fx3p.c -lm && "$out/kits" > "$out/kits.txt" && echo "kits: every voice ok"
cc -O2 -o "$out/midi" tests/midi.c src/engine.c src/fx3p.c -lm && "$out/midi" > "$out/midi.txt" && echo "midi + click ok"
cc -O2 -o "$out/bass" tests/bass.c src/engine.c src/fx3p.c -lm && "$out/bass" > "$out/bass.txt" && echo "303 ok"
cc -O2 -o "$out/perf" tests/perf.c src/engine.c src/fx3p.c -lm && "$out/perf" > "$out/perf.txt" && echo "song + perf ok"
cc -O2 -DMOL_TEST -o "$out/seq" tests/seq.c src/engine.c src/fx3p.c -lm && "$out/seq" > "$out/seq.txt" && echo "sequencer ok"
cc -O2 -o "$out/p1" tests/p1.c src/engine.c src/fx3p.c -lm && "$out/p1" > "$out/p1.txt" && echo "phase 1 sound ok"
cc -O2 -o "$out/efx" tests/efx.c src/engine.c src/fx3p.c -lm && "$out/efx" > "$out/efx.txt" && echo "effects ok"
cc -O2 -DMOL_TEST -o "$out/struct" tests/struct.c src/engine.c src/fx3p.c -lm && "$out/struct" > "$out/struct.txt" && echo "structures, mods, 22 effects, input ok"
cc -O2 -o "$out/sess" tests/sess.c src/ui.c src/engine.c src/fx3p.c -lm && "$out/sess" > "$out/sess.txt" && echo "sessions ok"
cc -O2 -o "$out/migrate" tests/migrate.c src/engine.c src/fx3p.c -lm && "$out/migrate"
cc -O2 -o "$out/fx" tests/fx.c src/engine.c src/fx3p.c -lm && "$out/fx"
cc -O2 -o "$out/render" tests/render.c src/engine.c src/fx3p.c -lm && "$out/render" "$out/groove.wav"
cc -O2 -o "$out/shots" tests/shots.c src/ui.c src/engine.c src/fx3p.c -lm
for s in snd snd2 cfg osc flt mod amp efx mix func plock stephold mute pad4d browse recguard subpage kits song xy link menu menuload pads; do "$out/shots" "$out/$s.ppm" $s; python3 -c "from PIL import Image; Image.open('$out/$s.ppm').save('$out/$s.png')"; done
# MPC-style recording: REC + timing correct (1/16 full, 1/16 at 50%, 1/8)
"$out/shots" "$out/rec.ppm" rec > "$out/rec.txt"
grep -q "step 4 vel 127 nudge 0" "$out/rec.txt" && grep -q "step 9 vel 8 nudge 2" "$out/rec.txt" && grep -q "step 12 vel 16 nudge 0" "$out/rec.txt" && echo "recording + TC ok"
echo "all tests passed"
