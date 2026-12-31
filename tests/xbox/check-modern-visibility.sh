#!/usr/bin/env bash
# Private source-only oracle. Serial C compilation; no media, game or emulator.
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
here=$(cd "$(dirname "$0")" && pwd); out=${1:?usage: check-modern-visibility.sh NEW_OUTPUT}; mkdir -p "$out";out=$(cd "$out" && pwd);cc=${CC:-clang}
mkdir -p "$out/shadow/bgfx_glue"
python3 - "$root/src/bgfx_glue/modern_exec.c" "$out/shadow/bgfx_glue/modern_exec.c" <<'PY'
from pathlib import Path
import sys
s=Path(sys.argv[1]).read_text()
def insert(a,b):
 global s
 assert s.count(a)==1,a;s=s.replace(a,b)
a='        all &= (c->code & OUT_NEAR) && g.depthScale';insert(a,'        visstat[0]++; if ((c->code & OUT_NEAR) && g.depthScale>0 && c->w>g.depthNear) visstat[5]++;\n'+a)
a='        Vert* out = in == buf[0] ? buf[1] : buf[0];';insert(a,'        visstat[1]++;\n'+a)
a='            const u8 aOut = a->code & planes[p], bOut = b->code & planes[p];';insert(a,a+'\n            ++visstat[2]; if (aOut != bOut) visstat[3]++;')
a='                any |= out[m].code;';insert(a,'                if (out[m].code & ~any) visstat[4]++;\n'+a)
Path(sys.argv[2]).write_text(s)
PY
cat >"$out/windows.h" <<'HEADER'
#include <stdint.h>
typedef struct { int64_t QuadPart; } LARGE_INTEGER;
int QueryPerformanceCounter(LARGE_INTEGER *v);
int QueryPerformanceFrequency(LARGE_INTEGER *v);
HEADER
flags=(-std=gnu2x -Wno-ignored-attributes -O2 -fwrapv -fno-strict-aliasing -fno-fast-math -ffunction-sections -fdata-sections
 -DRE_64 -DRE_STANDALONE -DNXDK -DRE_MODERN_RENDERER -DRS3D_FAST_FINITE=1 -DRS3D_FAST_CLAMP=1 -DRS3D_NV2A_COMPACT_QUEUE=1
 -I"$out/shadow" -I"$out" -I"$root/src/bgfx_glue" -I"$root/src/s30/include" -I"$root/third_party/bgfx/include" -I"$root/src" -I"$root/types" -include "$root/src/re/prelude.h")
if [[ ${SANITIZE:-0} == 1 ]];then flags+=(-fsanitize=address,undefined -fno-sanitize-recover=all);fi
for f in xbox/modern_clip xbox/modern_state bgfx_glue/modern_rt;do "$cc" "${flags[@]}" -c "$root/src/$f.c" -o "$out/${f##*/}.o";done
for mode in ordinary common fixed both; do
 extra=(); [[ "$mode" != common && "$mode" != both ]] || extra+=(-DRS3D_NV2A_COMMON_PLANE_STOP=1)
 [[ "$mode" != fixed && "$mode" != both ]] || extra+=(-DRS3D_NV2A_SKIP_EMPTY_PLANES=1)
 "$cc" "${flags[@]}" "${extra[@]}" "$here/modern_visibility_oracle.c" "$out/modern_clip.o" "$out/modern_state.o" "$out/modern_rt.o" -Wl,--gc-sections -lm -o "$out/$mode"
 "$out/$mode" >"$out/$mode.bin" 2>"$out/$mode.receipt";printf '%s: ' "$mode";cat "$out/$mode.receipt";cmp "$out/ordinary.bin" "$out/$mode.bin"
done
wc -c "$out/ordinary.bin";sha256sum "$out/ordinary.bin"
