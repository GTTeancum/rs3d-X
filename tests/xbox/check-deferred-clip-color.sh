#!/usr/bin/env bash
# Donor-free, actual renderer at both settings. Compiles host oracle or native
# same-image receipt only; never launches an emulator or touches title files.
set -euo pipefail
mode=${1:?usage: check-deferred-clip-color.sh host|xbox NEW_OUTPUT};o=${2:?};mkdir -p "$o";o=$(cd "$o"&&pwd)
r=$(cd "$(dirname "$0")/../.."&&pwd)
f=(-std=gnu23 -O2 -fwrapv -fno-strict-aliasing -fno-fast-math -DRE_STANDALONE -DRE_MODERN_RENDERER -DRS3D_NV2A_CLIP_COUNTS=1
   -I"$r/src/s30/include" -I"$r/third_party/bgfx/include" -I"$r/src" -I"$r/types" -include "$r/src/re/prelude.h")
[[ ${RS3D_NV2A_COMPACT_QUEUE:-1} != 1 ]]||f+=(-DRS3D_NV2A_COMPACT_QUEUE=1)
[[ ${RS3D_FAST_FINITE:-1} != 1 ]]||f+=(-DRS3D_FAST_FINITE=1)
[[ ${RS3D_NV2A_INLINE_FINITE_BITS:-1} != 1 ]]||f+=(-DRS3D_NV2A_INLINE_FINITE_BITS=1)
[[ ${RS3D_FAST_CLAMP:-1} != 1 ]]||f+=(-DRS3D_FAST_CLAMP=1)
case "$mode" in
 host) cc=${CC:-clang};ext=o;f+=(-DRE_64 -DNXDK -Wno-ignored-attributes -DRS3D_CLIP_COLOR_HOST=1)
       if [[ ${SANITIZE:-0} == 1 ]];then f+=(-fsanitize=address,undefined -fno-sanitize-recover=all);fi;;
 xbox) cc=nxdk-cc;ext=obj;;
 *) exit 2;;
esac
objs=()
for variant in Canonical Deferred;do
  x=(); [[ "$variant" != Deferred ]]||x+=(-DRS3D_NV2A_DEFER_CLIP_COLOR=1)
  "$cc" "${f[@]}" -ffreestanding "${x[@]}" -Dxbox_ModernClipTriangle="clip$variant" -Dxbox_ClipPathCountsTake="counts$variant" -c "$r/src/xbox/modern_clip.c" -o "$o/$variant.$ext"
  objs+=("$o/$variant.$ext")
done
"$cc" "${f[@]}" -c "$r/tests/xbox/deferred_clip_color_oracle.c" -o "$o/main.$ext"
objs+=("$o/main.$ext")
if [[ "$mode" == host ]];then
 "$cc" "${f[@]}" "${objs[@]}" -lm -o "$o/check";"$o/check"
else
 cat > "$o/Makefile" <<MAKEFILE
XBE_TITLE = Deferred_Clip_Color_Parity
GEN_XISO = clip-color.iso
LDFLAGS += -map:"$o/fixture.map"
include \$(NXDK_DIR)/Makefile
MAKEFILE
 make -C "$o" "OBJS=${objs[*]}"
fi
