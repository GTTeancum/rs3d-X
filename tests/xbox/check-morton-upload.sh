#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd);out=${1:?usage: check-morton-upload.sh NEW_DIRECTORY}
mkdir -p "$out";out=$(cd "$out" && pwd)
cc=${CC:-clang}
flags=(-std=gnu2x -O2 -DRE_64 -DRE_STANDALONE -DNXDK -DRE_MODERN_RENDERER -Wno-ignored-attributes -I"$root/src/s30/include" -I"$root/third_party/bgfx/include" -I"$root/src" -I"$root/types" -include "$root/src/re/prelude.h")
for pass in ref cursor;do
 name=reference_upload;extra=();[[ $pass == cursor ]] && { name=cursor_upload;extra=(-DRS3D_NV2A_MORTON_UPLOAD=1); }
 {
  printf '#include "xbox/nv2a_draw.h"\n#include "xbox/morton_upload.h"\nextern bool texture_initialized;\nextern void retire_%s(void);\n#define initialized texture_initialized\n#define finish_gpu retire_%s\n#define xbox_NvTextureUpdate %s\n' "$pass" "$pass" "$name"
  sed -n '/^static uint32_t swizzled_index(/,/^bool xbox_NvTextureCreate(/{/^bool xbox_NvTextureCreate(/!p;}' "$root/src/xbox/nv2a_draw.c"
 } >"$out/$pass.c"
 "$cc" "${flags[@]}" "${extra[@]}" -c "$out/$pass.c" -o "$out/$pass.o"
done
"$cc" "${flags[@]}" "$root/tests/xbox/morton_upload_parity.c" "$out/ref.o" "$out/cursor.o" -o "$out/parity"
"$out/parity"
