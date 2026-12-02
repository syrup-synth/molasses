#!/bin/sh
# Build the web version: one self-contained page (build/web/index.html). Needs clang with the wasm32 target.
set -e
root=$(cd "$(dirname "$0")/../.." && pwd); out=$root/build/web; mkdir -p "$out"
clang --target=wasm32 -O2 -ffreestanding -nostdlib -fno-builtin -Wall -Wextra -Wno-unused-parameter -Werror \
  -Wl,--no-entry -Wl,--export-dynamic -Wl,--initial-memory=16777216 -Wl,-z,stack-size=262144 \
  -o "$out/molasses.wasm" "$root/platform/web/web.c" "$root/src/engine.c" "$root/src/fx3p.c" "$root/src/ui.c"
python3 - "$root/platform/web/shell.html" "$out/molasses.wasm" "$out/index.html" <<'PY'
import sys, base64
shell, wasm, out = sys.argv[1:]
h = open(shell).read().replace("%WASM%", base64.b64encode(open(wasm, "rb").read()).decode())
open(out, "w").write(h)
PY
echo "built $out/index.html ($(wc -c < "$out/index.html") bytes)"
# the page's script must parse (one stray comment once blanked the whole page)
if command -v node >/dev/null; then
  python3 -c "import sys; h=open(sys.argv[1]).read(); open(sys.argv[2],'w').write(h.split('<script>')[1].split('</script>')[0])" "$out/index.html" "$out/page.js"
  node --check "$out/page.js" && echo "page script ok"
fi
