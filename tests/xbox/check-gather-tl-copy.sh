#!/usr/bin/env bash
# Actual native-compact producer before/after a single optional byte-copy switch.
set -euo pipefail
root=$(cd "$(dirname "$0")/../.."&&pwd);public=${RS3D_TEST_PUBLIC_SOURCE_ROOT:-$root}
out=${1:?usage: check-gather-tl-copy.sh NEW_OUTPUT_DIRECTORY};mkdir -p "$out";out=$(cd "$out"&&pwd);cc=${CC:-clang}
cat > "$out/windows.h" <<'HDR'
#include <stdint.h>
typedef struct {int64_t QuadPart;} LARGE_INTEGER;
int QueryPerformanceCounter(LARGE_INTEGER *v);int QueryPerformanceFrequency(LARGE_INTEGER *v);
HDR
flags=(-Wno-ignored-attributes -std=gnu2x -O2 -ffp-contract=off -fwrapv -fno-strict-aliasing -ffunction-sections -fdata-sections
 -DRE_64 -DRE_STANDALONE -DNXDK -DRE_MODERN_RENDERER -DRS3D_NV2A_COMPACT_QUEUE=1 -DRS3D_TEST_WIDE_FAN_GUARDS=1
 -DRS3D_NV2A_DRAW_KEY_EQUAL=1 -DRS3D_NV2A_COMMON_PLANE_STOP=1 -DRS3D_FAST_FINITE=1 -DRS3D_FAST_CLAMP=1
 -I"$out" -I"$root/src" -I"$public/src/s30/include" -I"$public/third_party/bgfx/include" -I"$public/src" -I"$public/types" -include "$public/src/re/prelude.h")
"$cc" -O2 -I"$root/src" "$root/tests/xbox/gather_tl_copy_fixture.c" -o "$out/raw";"$out/raw"
common=()
for f in xbox/modern_clip xbox/modern_state bgfx_glue/modern_rt;do
 obj="$out/${f##*/}.o";"$cc" "${flags[@]}" -c "$public/src/$f.c" -o "$obj";common+=("$obj")
done
for pass in scalar wide;do
 ext=();if [[ "$pass" == wide ]];then ext+=(-DRS3D_NV2A_GATHER_WIDE_TL_COPY=1);fi
 "$cc" "${flags[@]}" "${ext[@]}" "$root/tests/xbox/modern_compact_queue_oracle.c" "${common[@]}" -Wl,--gc-sections -lm -o "$out/$pass"
 "$out/$pass" >"$out/$pass.bin"
done
cmp "$out/scalar.bin" "$out/wide.bin";sha256sum "$out/scalar.bin";wc -c "$out/scalar.bin"
