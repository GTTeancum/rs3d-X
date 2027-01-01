#!/usr/bin/env bash
# Linux host only. The actual standalone NXDK source/header build and
# GPU-visible native display-list check use build-modern-dl-fixture.sh.
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
out=${1:?usage: check-modern-compact-queue.sh NEW_OUTPUT_DIRECTORY [stride|tl-carry]}
mode=${2:-stride}
case "$mode" in
 stride) passes=(full compact);;
 tl-carry) passes=(compact compact-carry);;
 *) echo "Unknown test mode: $mode" >&2;exit 2;;
esac
mkdir -p "$out"; out=$(cd "$out" && pwd)
cc=${CC:-clang}
cat >"$out/windows.h" <<'HEADER'
// Only timing functions unreachable in this host-only producer oracle use these.
#include <stdint.h>
typedef struct { int64_t QuadPart; } LARGE_INTEGER;
int QueryPerformanceCounter(LARGE_INTEGER *v);
int QueryPerformanceFrequency(LARGE_INTEGER *v);
HEADER
flags=(-Wno-ignored-attributes -std=gnu2x -O2 -fwrapv -fno-strict-aliasing -ffunction-sections -fdata-sections
 -DRE_64 -DRE_STANDALONE -DNXDK -DRE_MODERN_RENDERER -DRS3D_FAST_FINITE=1 -DRS3D_FAST_CLAMP=1
 -I"$out" -I"$root/src/s30/include" -I"$root/third_party/bgfx/include" -I"$root/src" -I"$root/types"
 -include "$root/src/re/prelude.h")
for pass in "${passes[@]}";do
  ext=();if [[ "$pass" != full ]];then ext+=(-DRS3D_NV2A_COMPACT_QUEUE=1);fi
  if [[ "$mode" == tl-carry ]];then ext+=(-DRS3D_TEST_TL_CARRY_RUNS=1 -DRS3D_NV2A_DRAW_KEY_EQUAL=1 -DRS3D_NV2A_COMMON_PLANE_STOP=1);fi
  if [[ "$pass" == compact-carry ]];then ext+=(-DRS3D_NV2A_GATHER_TL_CARRY=1);fi
  "$cc" "${flags[@]}" "${ext[@]}" "$root/tests/xbox/modern_compact_queue_oracle.c" "$root/src/xbox/modern_clip.c" \
    "$root/src/xbox/modern_state.c" "$root/src/bgfx_glue/modern_rt.c" -Wl,--gc-sections -lm -o "$out/$pass"
  "$out/$pass" >"$out/$pass.bin"
done
cmp "$out/${passes[0]}.bin" "$out/${passes[1]}.bin"
sha256sum "$out/${passes[0]}.bin"
