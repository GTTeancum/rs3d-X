#!/usr/bin/env bash
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd);root=$(cd "$here/../../.." && pwd)
out=${1:?usage: check.sh NEW_DIRECTORY};mkdir -p "$out";out=$(cd "$out" && pwd)
cc=${CC:-clang}
flags=(-std=gnu2x -O1 -DRE_64 -DRE_STANDALONE -DNXDK -DRE_MODERN_RENDERER -Wno-ignored-attributes -I"$root/src/s30/include" -I"$root/third_party/bgfx/include" -I"$root/src" -I"$root/types" -I"$out" -I"$here" -include "$root/src/re/prelude.h")
# Unchanged production converter/bleed/mip routines plus actual candidate
# path. Do not duplicate the renderer's material preparation in this fixture.
python3 - "$root/src/bgfx_glue/modern_tex.c" "$out/prep.inc" <<'PY'
from pathlib import Path
import sys
s=Path(sys.argv[1]).read_text()
def part(a,b):
    n=s.index(a);return s[n:s.index(b,n)]
Path(sys.argv[2]).write_text(part('enum { MAX_TEXTURES','static ModernTex* s_tex')+
                            'static ModernTex *s_tex[MAX_TEXTURES];\n'+
                            part('u8 modern_TexRotatePalette(','// Animated textures:')+
                            part('static void Halve(','u16 modern_TexBind('))
PY
for storage in 0 1;do
  objs=()
  for borrow in 0 1;do for lut in 0 1;do
    name=prep_${borrow}${lut}; extra=();o="$out/$name-$storage.o"
    [[ "$borrow" == 0 ]]||extra+=(-DRS3D_NV2A_BORROW_RGBA=1)
    [[ "$lut" == 0 ]]||extra+=(-DRS3D_NV2A_PALETTE_LUT=1)
    [[ "$storage" == 0 ]]||extra+=(-DRS3D_NV2A_PALETTE_STORAGE=1)
    "$cc" "${flags[@]}" "${extra[@]}" -DMATERIAL_PREP_FN="$name" -c "$here/bridge.c" -o "$o"
    objs+=("$o")
  done;done
  "$cc" "${flags[@]}" "$here/compare.c" "${objs[@]}" -o "$out/compare-$storage";"$out/compare-$storage"
done
"$cc" "${flags[@]}" -DRS3D_NV2A_BORROW_RGBA=1 -Dmalloc=trace_malloc -Dfree=trace_free -Dabort=trace_abort \
  -c "$root/src/xbox/bgfx_texture.c" -o "$out/provider.o"
"$cc" "${flags[@]}" -DRS3D_NV2A_BORROW_RGBA=1 "$here/provider.c" "$out/provider.o" -o "$out/provider";"$out/provider"
