#!/usr/bin/env bash
# Linux x86-64, Clang, manufactured inputs only. Rebuilds both OFF/ON arms
# from this checkout. No title input, code generation or emulator launch.
set -euo pipefail
root=$(cd "$(dirname "$0")/../.."&&pwd);q=$root/tests/xbox
out=${1:?usage: check-terrain-tri-specialization.sh NEW_OUTPUT_DIRECTORY}
mkdir -p "$out";out=$(cd "$out"&&pwd);cc=${CC:-clang}
cat >"$out/windows.h" <<'HDR'
#include <stdint.h>
typedef struct { int64_t QuadPart; } LARGE_INTEGER;
int QueryPerformanceCounter(LARGE_INTEGER*);int QueryPerformanceFrequency(LARGE_INTEGER*);
HDR
flags=(-Wno-ignored-attributes -std=gnu2x -O2 -ffp-contract=off -fwrapv -fno-strict-aliasing -ffunction-sections -fdata-sections -D_GNU_SOURCE
 -DRE_64 -DRE_STANDALONE -DNXDK -DRE_MODERN_RENDERER -DRS3D_NV2A_COMPACT_QUEUE=1 -DRS3D_NV2A_DRAW_KEY_EQUAL=1
 -DRS3D_NV2A_GATHER_TERRAIN_KEY=1 -DRS3D_NV2A_COMMON_PLANE_STOP=1 -DRS3D_FAST_FINITE=1 -DRS3D_FAST_CLAMP=1
 -I"$out" -I"$root/src/s30/include" -I"$root/third_party/bgfx/include" -I"$root/src" -I"$root/types" -include "$root/src/re/prelude.h")
common=()
for f in xbox/modern_state xbox/modern_clip bgfx_glue/modern_rt hal/hmap;do
 obj="$out/${f##*/}.o";"$cc" "${flags[@]}" -c "$root/src/$f.c" -o "$obj";common+=("$obj")
done
for src in terrain_tri_direct_oracle terrain_base_key_oracle;do
 for arm in off on;do
  extra=();[[ $arm == off ]]||extra=(-DRS3D_NV2A_TERRAIN_TRI_SPECIALIZE=1)
  "$cc" "${flags[@]}" "${extra[@]}" "$q/$src.c" "${common[@]}" -lm -Wl,--gc-sections -o "$out/$src-$arm"
  "$out/$src-$arm" >"$out/$src-$arm.bin" 2>"$out/$src-$arm.log" || { cat "$out/$src-$arm.log";exit 1; }
  cat "$out/$src-$arm.log";sha256sum "$out/$src-$arm.bin";wc -c "$out/$src-$arm.bin"
 done
 cmp "$out/$src-off.bin" "$out/$src-on.bin";cmp "$out/$src-off.log" "$out/$src-on.log"
done
echo 'PASS raw ordinary FP/fault/early-state and full allocator/height/sort/clip producer comparisons. Not a timing result.'
