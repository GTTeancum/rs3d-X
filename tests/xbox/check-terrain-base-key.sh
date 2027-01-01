#!/usr/bin/env bash
# Manufactured terrain through the actual grid helper, renderer, native state
# and clipper, with controlled allocator failures. Never loads title data.
set -euo pipefail
root=$(cd "$(dirname "$0")/../.."&&pwd);pub=${RS3D_TEST_PUBLIC_SOURCE_ROOT:-$root}
out=${1:?usage: check-terrain-base-key.sh NEW_OUTPUT_DIRECTORY};mkdir -p "$out";out=$(cd "$out"&&pwd);cc=${CC:-clang}
cat >"$out/windows.h" <<'HDR'
#include <stdint.h>
typedef struct { int64_t QuadPart; } LARGE_INTEGER;
int QueryPerformanceCounter(LARGE_INTEGER*);int QueryPerformanceFrequency(LARGE_INTEGER*);
HDR
flags=(-Wno-ignored-attributes -std=gnu2x -O2 -ffp-contract=off -fwrapv -fno-strict-aliasing -ffunction-sections -fdata-sections
 -DRE_64 -DRE_STANDALONE -DNXDK -DRE_MODERN_RENDERER -DRS3D_NV2A_COMPACT_QUEUE=1 -DRS3D_NV2A_DRAW_KEY_EQUAL=1
 -DRS3D_NV2A_COMMON_PLANE_STOP=1 -DRS3D_FAST_FINITE=1 -DRS3D_FAST_CLAMP=1 -I"$out" -I"$root/src"
 -I"$pub/src/s30/include" -I"$pub/third_party/bgfx/include" -I"$pub/src" -I"$pub/types" -include "$pub/src/re/prelude.h")
for d in nodither dither;do
  opts=();if [[ "$d" == dither ]];then opts=(-DRS3D_NV2A_ORIGINAL_DITHER=1);fi
  common=()
  for f in xbox/modern_state xbox/modern_clip bgfx_glue/modern_rt hal/hmap;do
    obj="$out/$d-${f##*/}.o"
    "$cc" "${flags[@]}" "${opts[@]}" -c "$pub/src/$f.c" -o "$obj";common+=("$obj")
  done
  for v in control cached;do
    ext=();if [[ "$v" == cached ]];then ext=(-DRS3D_NV2A_GATHER_TERRAIN_KEY=1);fi
    "$cc" "${flags[@]}" "${opts[@]}" "${ext[@]}" "$root/tests/xbox/terrain_base_key_oracle.c" "${common[@]}" -lm -Wl,--gc-sections -o "$out/$d-$v"
    "$out/$d-$v" >"$out/$d-$v.bin" 2>"$out/$d-$v.log" || { cat "$out/$d-$v.log";exit 1; }
    cat "$out/$d-$v.log"
  done
  cmp "$out/$d-control.bin" "$out/$d-cached.bin";sha256sum "$out/$d-control.bin";wc -c "$out/$d-control.bin"
  python3 - "$out/$d-control.log" "$out/$d-cached.log" <<'PY'
import re,sys
def fields(p):return {k:int(v) for k,v in re.findall(r'([A-Za-z]+)=([0-9]+)',open(p).read())}
b,c=map(fields,sys.argv[1:])
assert b['eligibleKeys']>c['eligibleKeys']>0 and b['fallbackKeys']==c['fallbackKeys']>0
for k in set(b)-{'eligibleKeys'}:assert b[k]==c[k],(k,b[k],c[k])
print('fewer exact eligible MakeKey calls; fallback calls and remaining coverage match')
PY
done
# Dither membership really changed the exercised keys; two identical pairs
# alone would not establish that this build switch or its state was observed.
if cmp -s "$out/nodither-control.bin" "$out/dither-control.bin";then echo 'missing dither variation';exit 1;fi
