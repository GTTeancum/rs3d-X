#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd); out=${1:?usage: check-shell-scratch.sh OUTPUT_DIRECTORY}
mkdir -p "$out/hal";out=$(cd "$out" && pwd)
cc=${CC:-clang};: >"$out/windows.h";printf 'typedef struct {unsigned char red,green,blue;} GAMMA_RAMP_ENTRY;\nvoid XVideoSetGammaRamp(unsigned,GAMMA_RAMP_ENTRY*,unsigned);\n' >"$out/hal/video.h"
printf 'void debugPrint(const char*,...);\n' >"$out/hal/debug.h"
flags=(-std=gnu2x -O2 -DRE_64 -DRE_STANDALONE -DNXDK -DRE_MODERN_RENDERER -Wno-ignored-attributes -ffunction-sections -fdata-sections -I"$out" -I"$root/src/s30/include" -I"$root/third_party/bgfx/include" -I"$root/src" -I"$root/types" -include "$root/src/re/prelude.h")
for m in ref shared;do
 extra=();[[ $m == shared ]] && extra=(-DRS3D_NV2A_SHARED_SHELL_SCRATCH=1)
 "$cc" "${flags[@]}" "${extra[@]}" "$root/tests/xbox/shell_scratch_lifetime.c" -Wl,--gc-sections -lm -o "$out/$m"
 "$out/$m" >"$out/$m.bin"
done
cmp "$out/ref.bin" "$out/shared.bin";sha256sum "$out/ref.bin"
