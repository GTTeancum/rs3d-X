#!/usr/bin/env bash
# Donor-free; same-image literal vs positive-normal clip checks. Does not run Xemu.
set -euo pipefail
mode=${1:?usage: check-clip-normal-range.sh host|xbox NEW_OUTPUT};o=${2:?};mkdir -p "$o";o=$(cd "$o"&&pwd);r=$(cd "$(dirname "$0")/../.."&&pwd)
f=(-std=gnu23 -O2 -fwrapv -fno-strict-aliasing -fno-fast-math -DRE_STANDALONE -DRE_MODERN_RENDERER -DRS3D_NV2A_CLIP_COUNTS=1 -DRS3D_FAST_FINITE=1 -DRS3D_NV2A_INLINE_FINITE_BITS=1 -DRS3D_FAST_CLAMP=1
   -I"$r/src/s30/include" -I"$r/third_party/bgfx/include" -I"$r/src" -I"$r/types" -include "$r/src/re/prelude.h")
[[ ${RS3D_NV2A_COMPACT_QUEUE:-1} != 1 ]]||f+=(-DRS3D_NV2A_COMPACT_QUEUE=1)
for name in RS3D_NV2A_DEFER_CLIP_COLOR RS3D_NV2A_CLIP_RUN_FINITE RS3D_NV2A_CLIP_UNCHANGED_PLANE;do
    [[ ${!name:-0} != 1 ]]||f+=("-D$name=1")
done
case "$mode" in
 host) cc=${CC:-clang};ext=o;f+=(-DRE_64 -DNXDK -Wno-ignored-attributes -DRS3D_CLIP_COLOR_HOST=1);;
 xbox) cc=nxdk-cc;ext=obj;;
 *)exit 2;;
esac
oj=()
for v in Canonical Deferred;do
    x=();tag=Ref;if [[ $v == Deferred ]];then x+=(-DRS3D_NV2A_CLIP_NORMAL_RANGE=1);tag=New;fi
    "$cc" "${f[@]}" "${x[@]}" -ffreestanding -DRS3D_TEST_CLIP_NORMAL_PROBE=rs3d_Normal$tag -DRS3D_TEST_CLIP_NORMAL_NOTE=rs3d_Normal${tag}Note -Dxbox_ModernClipTriangle=clip$v -Dxbox_ClipTriangleForRun=clipRun$v -Dxbox_ClipPathCountsTake=counts$v -c "$r/src/xbox/modern_clip.c" -o "$o/$v.$ext";oj+=("$o/$v.$ext")
    # Exactly the ordinary production shape: no coverage hooks or profile
    # definitions can prevent (or conceal) target speculation in this copy.
    "$cc" "${f[@]}" "${x[@]}" -ffreestanding -URS3D_NV2A_CLIP_COUNTS -Dxbox_ModernClipTriangle=clipPlain$tag -Dxbox_ClipTriangleForRun=clipPlainRun$tag -c "$r/src/xbox/modern_clip.c" -o "$o/plain$tag.$ext";oj+=("$o/plain$tag.$ext")
done
"$cc" "${f[@]}" -c "$r/tests/xbox/clip_normal_range_oracle.c" -o "$o/main.$ext";oj+=("$o/main.$ext")
if [[ $mode == host ]];then "$cc" "${f[@]}" "${oj[@]}" -lm -o "$o/check";"$o/check";else
cat >"$o/Makefile" <<MAKEFILE
XBE_TITLE = Clip_Normal_Range_Parity
GEN_XISO = clip-normal.iso
LDFLAGS += -map:"$o/fixture.map"
include \$(NXDK_DIR)/Makefile
MAKEFILE
make -C "$o" "OBJS=${oj[*]}"
fi
