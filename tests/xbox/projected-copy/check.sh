#!/usr/bin/env bash
# Same-image CPU differential; optional Xbox image is built, never launched.
set -euo pipefail
mode=${1:?usage: check.sh host|xbox NEW_OUTPUT};o=${2:?};mkdir -p "$o";o=$(cd "$o"&&pwd)
r=$(cd "$(dirname "$0")/../../.."&&pwd)
f=(-std=gnu23 -O2 -fwrapv -fno-strict-aliasing -fno-fast-math -DRE_STANDALONE -DRE_MODERN_RENDERER -DRS3D_NV2A_CLIP_COUNTS=1
   -I"$r/src/s30/include" -I"$r/third_party/bgfx/include" -I"$r/src" -I"$r/types" -include "$r/src/re/prelude.h")
for opt in RS3D_NV2A_DEFER_CLIP_COLOR RS3D_NV2A_COMPACT_QUEUE RS3D_FAST_FINITE RS3D_FAST_CLAMP RS3D_NV2A_INLINE_FINITE_BITS;do
  [[ ${!opt:-1} != 1 ]]||f+=("-D$opt=1")
done
for opt in RS3D_NV2A_CLIP_UNCHANGED_PLANE RS3D_NV2A_CLIP_RUN_FINITE;do [[ ${!opt:-0} != 1 ]]||f+=("-D$opt=1");done
case "$mode" in
 host) cc=${CC:-clang};ext=o;f+=(-DRE_64 -DNXDK -Wno-ignored-attributes -DRS3D_CLIP_COLOR_HOST=1)
       if [[ ${SANITIZE:-0} == 1 ]];then f+=(-fsanitize=address,undefined -fno-sanitize-recover=all);fi;;
 xbox) cc=nxdk-cc;ext=obj;;*)exit 2;;
esac
objs=()
for v in Canonical Deferred;do
  opt=();[[ $v != Deferred ]]||opt+=(-DRS3D_NV2A_INLINE_PROJECTED_COPY=1)
  printf '#include <string.h>\nextern void *copy%s(void*,const void*,size_t);\n#define memcpy copy%s\n' "$v" "$v" > "$o/$v.c"
  cat "$r/src/xbox/modern_clip.c" >> "$o/$v.c"
  "$cc" "${f[@]}" -ffreestanding "${opt[@]}" -Dxbox_ModernClipTriangle="clip$v" -Dxbox_ClipPathCountsTake="counts$v" -Dxbox_ClipTriangleForRun="run$v" -c "$o/$v.c" -o "$o/$v.$ext"
  objs+=("$o/$v.$ext")
done
"$cc" "${f[@]}" -c "$r/tests/xbox/projected-copy/oracle.c" -o "$o/main.$ext";objs+=("$o/main.$ext")
if [[ "$mode" == host ]];then
 "$cc" "${f[@]}" "${objs[@]}" -lm -o "$o/check"; "$o/check"
else
 cat > "$o/Makefile" <<MAKEFILE
XBE_TITLE = Projected_Vertex_Commit
GEN_XISO = projected-copy.iso
LDFLAGS += -map:"$o/fixture.map"
include \$(NXDK_DIR)/Makefile
MAKEFILE
 make -C "$o" "OBJS=${objs[*]}"
fi
