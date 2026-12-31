#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd);out=${1:?usage: check-texture-palette.sh OUTPUT_DIRECTORY}
mkdir -p "$out";out=$(cd "$out" && pwd);cc=${CC:-clang}
flags=(-std=gnu2x -O2 -fwrapv -fno-strict-aliasing -DRE_64 -DRE_STANDALONE -DNXDK -DRE_MODERN_RENDERER -Wno-ignored-attributes -ffunction-sections -fdata-sections -I"$root/src/s30/include" -I"$root/third_party/bgfx/include" -I"$root/src" -I"$root/types" -include "$root/src/re/prelude.h")
if [[ "${SANITIZE:-0}" == 1 ]];then flags+=(-fsanitize=address,undefined -fno-sanitize-recover=all);fi
for v in ref compact;do opts=();[[ $v == compact ]] && opts=(-DRS3D_NV2A_PALETTE_STORAGE=1)
 "$cc" "${flags[@]}" "${opts[@]}" "$root/tests/xbox/texture_palette_lifetime.c" "$root/src/dx_glue/d3d_blit.c" -Wl,--gc-sections -lm -o "$out/$v"
 "$out/$v" >"$out/$v.bin"
done
cmp "$out/ref.bin" "$out/compact.bin";sha256sum "$out/ref.bin"
