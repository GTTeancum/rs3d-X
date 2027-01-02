#!/usr/bin/env bash
set -euo pipefail
h=$(cd "$(dirname "$0")"&&pwd);s=$(cd "$h/../../.."&&pwd);r=${RS3D_TEST_BASE_TREE:-$s};o=${1:?use fresh private build dir};mkdir -p "$o";cc=${CC:-clang};f=(-std=gnu2x -O2 -fwrapv -fno-strict-aliasing -fno-fast-math -DRE_STANDALONE -DRE_MODERN_RENDERER -DRE_64 -DNXDK -Wno-attributes -DRS3D_NV2A_COMPACT_QUEUE=1 -DRS3D_SUBMIT_DIRECT_STAGE=1 -DRS3D_FAST_FINITE=1 -DRS3D_FAST_CLAMP=1 -DRS3D_NV2A_INLINE_FINITE_BITS=1 -DRS3D_NV2A_DEFER_CLIP_COLOR=1 -I"$s/src" -I"$r/src/s30/include" -I"$r/third_party/bgfx/include" -I"$r/src" -I"$r/types" -I"$r/tests/xbox" -include "$r/src/re/prelude.h"); [[ ${HD720:-1} != 1 ]]||f+=(-DRS3D_NV2A_NATIVE_HD720=1);new=(-DRS3D_NV2A_INSIDE_POSITION_REUSE=1)
"$cc" "${f[@]}" -ffreestanding -c "$s/src/xbox/modern_clip.c" -o "$o/base.o"
for lane in ref direct;do
 x=();[[ $lane == ref ]]||x=("${new[@]}");{ printf '#include <string.h>\nextern void*rs3d_submit_copy_%s(void*,const void*,size_t);\n#define memcpy rs3d_submit_copy_%s\n' "$lane" "$lane";cat "$s/src/xbox/modern_submit.c"; } > "$o/$lane.c"
 "$cc" "${f[@]}" "${x[@]}" -Dxbox_ModernSubmitDraws="rs3d_submit_$lane" -c "$o/$lane.c" -o "$o/$lane.o";done
for lane in ordered hook plain;do
 hook=();tag=();case $lane in ordered)hook=(-DRS3D_TEST_INSIDE_POSITION_HOOK=xip_ordered_note);;hook)hook=(-DRS3D_TEST_INSIDE_POSITION_HOOK=xip_strict_note);tag=(-DRS3D_XIP_HOOKED=1);;esac
 "$cc" "${f[@]}" "${new[@]}" "${hook[@]}" -ffreestanding -c "$s/src/xbox/inside_position_reuse.c" -o "$o/$lane-in.o"
 if [[ $lane == ordered ]];then "$cc" "${f[@]}" "$h/ordered.c" "$r/src/xbox/modern_state.c" "$o/ref.o" "$o/direct.o" "$o/base.o" "$o/$lane-in.o" -lm -o "$o/ordered";else "$cc" "${f[@]}" "${new[@]}" "${tag[@]}" -DRS3D_XIP_HOST=1 "$h/strict.c" "$o/base.o" "$o/$lane-in.o" -lm -o "$o/$lane";fi
 "$o/$lane";done
if [[ $(uname -sm) == 'Linux x86_64' ]];then
 "$cc" "${f[@]}" "${new[@]}" -D_GNU_SOURCE "$h/faults.c" "$o/base.o" "$o/plain-in.o" -lm -o "$o/faults";"$o/faults";fi
