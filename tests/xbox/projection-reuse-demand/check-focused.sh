#!/usr/bin/env bash
set -euo pipefail
h=$(cd "$(dirname "$0")"&&pwd);r=$(cd "$h/../../.."&&pwd);b=${RS3D_TEST_BASE_TREE:-$r}
o=$(mktemp -d);trap 'rm -rf "$o"' EXIT
cc=${CC:-clang};f=(-std=gnu2x -O2 -fwrapv -fno-strict-aliasing -fno-fast-math -DRE_STANDALONE -DRE_MODERN_RENDERER -DRE_64 -DNXDK -Wno-ignored-attributes -DRS3D_NV2A_COMPACT_QUEUE=1 -DRS3D_SUBMIT_DIRECT_STAGE=1 -DRS3D_FAST_FINITE=1 -DRS3D_FAST_CLAMP=1 -DRS3D_NV2A_DEFER_CLIP_COLOR=1 -I"$r/src" -I"$b/src/s30/include" -I"$b/third_party/bgfx/include" -I"$b/src" -I"$b/types" -include "$b/src/re/prelude.h");m=(-DRS3D_NV2A_PROJECTION_REUSE_DEMAND=1 -DRS3D_NV2A_PROFILE=1 -DRS3D_NV2A_DETAIL_PROFILE=1)
for l in ref measured;do x=();entry=xbox_pr_reference;clip=xbox_pr_reference_clip;if [[ $l == measured ]];then x=("${m[@]}");entry=xbox_ModernSubmitDraws;clip=xbox_ModernClipTriangle;fi
 "$cc" "${f[@]}" "${x[@]}" -Dxbox_ModernSubmitDraws=$entry -Dxbox_ModernClipTriangle=$clip -c "$r/src/xbox/modern_submit.c" -o "$o/$l.o"
 "$cc" "${f[@]}" "${x[@]}" -Dxbox_ModernClipTriangle=$clip -c "$r/src/xbox/modern_clip.c" -o "$o/$l-clip.o";done
"$cc" "${f[@]}" "${m[@]}" -DRS3D_PR_HOST_RECEIPT=1 "$h/native.c" "$b/src/xbox/modern_state.c" "$o/ref.o" "$o/ref-clip.o" "$o/measured.o" "$o/measured-clip.o" -lm -o "$o/probe"
"$o/probe"
