#!/usr/bin/env bash
# Independent donor-free, ordered actual native submission and clip regression.
set -euo pipefail
mode=${1:?usage: check-clip-run-finite.sh host|xbox NEW_OUTPUT};o=${2:?};mkdir -p "$o";o=$(cd "$o"&&pwd)
r=$(cd "$(dirname "$0")/../.."&&pwd)
f=(-std=gnu23 -O2 -fwrapv -fno-strict-aliasing -fno-fast-math -DRE_STANDALONE -DRE_MODERN_RENDERER -DRS3D_NV2A_CLIP_COUNTS=1 -DRS3D_SUBMIT_DIRECT_STAGE=1
 -DRS3D_FAST_FINITE=1 -DRS3D_NV2A_INLINE_FINITE_BITS=1 -DRS3D_FAST_CLAMP=1 -I"$r/src/s30/include" -I"$r/third_party/bgfx/include" -I"$r/src" -I"$r/types" -include "$r/src/re/prelude.h")
[[ ${RS3D_NV2A_COMPACT_QUEUE:-1} != 1 ]]||f+=(-DRS3D_NV2A_COMPACT_QUEUE=1)
[[ ${RS3D_NV2A_DEFER_CLIP_COLOR:-0} != 1 ]]||f+=(-DRS3D_NV2A_DEFER_CLIP_COLOR=1)
[[ ${RS3D_NV2A_CLIP_UNCHANGED_PLANE:-0} != 1 ]]||f+=(-DRS3D_NV2A_CLIP_UNCHANGED_PLANE=1)
case $mode in
 host)cc=${CC:-clang};ext=o;f+=(-DRE_64 -DNXDK -Wno-ignored-attributes -DRS3D_CLIP_RUN_HOST=1);;
 xbox)cc=nxdk-cc;ext=obj;;
 *)exit 2;;
esac
objs=()
for v in Canonical Candidate;do
 x=();s=ref
 if [[ $v == Candidate ]];then x+=(-DRS3D_NV2A_CLIP_RUN_FINITE=1);s=direct;fi
 "$cc" "${f[@]}" "${x[@]}" -ffreestanding -DRS3D_TEST_CLIP_RUN_FINITE=1 -Dxbox_ModernClipTriangle=clip$v -Dxbox_ClipPathCountsTake=counts$v -c "$r/src/xbox/modern_clip.c" -o "$o/clip$s.$ext"
 printf '#include <string.h>\nextern void *rs3d_submit_copy_%s(void*,const void*,size_t);\n#define memcpy rs3d_submit_copy_%s\n' "$s" "$s" > "$o/submit$s.c"
 cat "$r/src/xbox/modern_submit.c" >> "$o/submit$s.c"
 "$cc" "${f[@]}" "${x[@]}" -Dxbox_ModernClipTriangle=clip$v -Dxbox_ModernSubmitDraws=rs3d_submit_$s -c "$o/submit$s.c" -o "$o/submit$s.$ext"
 objs+=("$o/clip$s.$ext" "$o/submit$s.$ext")
done
"$cc" "${f[@]}" -c "$r/src/xbox/modern_state.c" -o "$o/state.$ext"
"$cc" "${f[@]}" -DRS3D_NV2A_CLIP_RUN_FINITE=1 -c "$r/tests/xbox/clip_run_finite_oracle.c" -o "$o/main.$ext"
objs+=("$o/state.$ext" "$o/main.$ext")
if [[ $mode == host ]];then "$cc" "${f[@]}" "${objs[@]}" -lm -o "$o/check";"$o/check";else
 cat > "$o/Makefile" <<MAKEFILE
XBE_TITLE = Clip_Run_Finite_Parity
GEN_XISO = clip-run.iso
LDFLAGS += -map:"$o/fixture.map"
include \$(NXDK_DIR)/Makefile
MAKEFILE
 make -C "$o" "OBJS=${objs[*]}"
fi
