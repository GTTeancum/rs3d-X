#!/usr/bin/env bash
# Standalone host correctness checks; no donor, console, SDK or game data needed.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd); b=$(cd "$here/../../.." && pwd)
if (($#>1));then echo "usage: $0 [output-directory]" >&2;exit 2;fi
if (($#));then mkdir -p "$1";o=$(cd "$1"&&pwd);else o=$(mktemp -d);trap 'rm -rf -- "$o"' EXIT;fi
cc=${CC:-clang}
"$cc" -std=c11 -O2 -I"$b/src" "$here/host.c" -o "$o/plans";"$o/plans"
"$cc" -std=c11 -O2 -I"$b/src" "$here/page-bounds.c" -o "$o/guards";"$o/guards"
opts=(-std=gnu2x -O2 -Wno-ignored-attributes -ffunction-sections -fdata-sections -DRE_64 -DRE_STANDALONE -DNXDK -DRE_MODERN_RENDERER -DRS3D_NV2A_NATIVE_INDEX8=1
 -I"$b/src" -I"$b/src/s30/include" -I"$b/third_party/bgfx/include" -I"$b/third_party/bx/include" -I"$b/types" -include "$b/src/re/prelude.h")
for layout in static compact;do
 extra=();if [[ "$layout" == compact ]];then extra+=(-DRS3D_NV2A_PALETTE_STORAGE=1);fi
 "$cc" "${opts[@]}" "${extra[@]}" -Dabort=fake_abort -c "$b/src/xbox/bgfx_texture.c" -o "$o/handle-$layout.o"
 "$cc" "${opts[@]}" "${extra[@]}" "$here/provider-faults.c" "$o/handle-$layout.o" -Wl,--gc-sections -lm -o "$o/faults-$layout"
 "$o/faults-$layout"
done
