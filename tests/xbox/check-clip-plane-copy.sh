#!/usr/bin/env bash
# Synthetic six-plane differential only. No original assets, emulator or clock.
set -euo pipefail
mode=${1:?usage: check-clip-plane-copy.sh host|xbox NEW_OUTPUT};o=${2:?};mkdir -p "$o";o=$(cd "$o"&&pwd);r=$(cd "$(dirname "$0")/../.."&&pwd)
f=(-std=gnu23 -O2 -fwrapv -fno-strict-aliasing -fno-fast-math -DRE_STANDALONE -DRE_MODERN_RENDERER -DRS3D_NV2A_CLIP_COUNTS=1 -DRS3D_FAST_FINITE=1 -DRS3D_NV2A_INLINE_FINITE_BITS=1 -DRS3D_FAST_CLAMP=1
   -I"$r/src/s30/include" -I"$r/third_party/bgfx/include" -I"$r/src" -I"$r/types" -include "$r/src/re/prelude.h")
[[ ${RS3D_NV2A_COMPACT_QUEUE:-1} != 1 ]]||f+=(-DRS3D_NV2A_COMPACT_QUEUE=1)
[[ ${RS3D_NV2A_DEFER_CLIP_COLOR:-0} != 1 ]]||f+=(-DRS3D_NV2A_DEFER_CLIP_COLOR=1)
[[ ${RS3D_NV2A_CLIP_RUN_FINITE:-0} != 1 ]]||f+=(-DRS3D_NV2A_CLIP_RUN_FINITE=1)
case "$mode" in
 host) cc=${CC:-clang};ext=o;f+=(-DRE_64 -DNXDK -Wno-ignored-attributes -DRS3D_CLIP_COLOR_HOST=1);;
 xbox) cc=nxdk-cc;ext=obj;;
 *)exit 2;;
esac
ojs=()
for v in Canonical Deferred;do
   add=();hook=Ref; if [[ $v == Deferred ]];then add+=(-DRS3D_NV2A_CLIP_UNCHANGED_PLANE=1);hook=New;fi
   "$cc" "${f[@]}" "${add[@]}" -ffreestanding -DRS3D_TEST_CLIP_PLANE_COPY=1 -Dxbox_TestClipPlaneCopy=rs3d_Plane$hook -Dxbox_ModernClipTriangle=clip$v -Dxbox_ClipTriangleForRun=clipRun$v -Dxbox_ClipPathCountsTake=counts$v -c "$r/src/xbox/modern_clip.c" -o "$o/$v.$ext";ojs+=("$o/$v.$ext")
done
"$cc" "${f[@]}" -c "$r/tests/xbox/clip_plane_copy_oracle.c" -o "$o/main.$ext";ojs+=("$o/main.$ext")
if [[ "$mode" == host ]];then "$cc" "${f[@]}" "${ojs[@]}" -lm -o "$o/check";"$o/check";else
cat >"$o/Makefile" <<MAKEFILE
XBE_TITLE = Clip_Plane_Copy_Parity
GEN_XISO = clip-plane.iso
LDFLAGS += -map:"$o/fixture.map"
include \$(NXDK_DIR)/Makefile
MAKEFILE
make -C "$o" "OBJS=${ojs[*]}"
fi
