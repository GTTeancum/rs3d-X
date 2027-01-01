#!/usr/bin/env bash
# Donor-free, no game/SDK/firmware/network changes and no emulator launch.
set -euo pipefail
h=$(cd "$(dirname "$0")"&&pwd);r=$(cd "$h/../../.."&&pwd);b=${RS3D_TEST_BASE_TREE:-$r}
o=${1:?new output directory};mkdir -p "$o";o=$(cd "$o"&&pwd)
: "${NXDK_DIR:?pinned NXDK required}"
f=(-std=gnu23 -O2 -DRE_STANDALONE -DRE_MODERN_RENDERER -DRS3D_NV2A_COMPACT_QUEUE=1
   -DRS3D_SUBMIT_DIRECT_STAGE=1 -DRS3D_FAST_FINITE=1 -DRS3D_FAST_CLAMP=1 -DRS3D_NV2A_DEFER_CLIP_COLOR=1
   -I"$r/src" -I"$b/src/s30/include" -I"$b/third_party/bgfx/include" -I"$b/src" -I"$b/types" -include "$b/src/re/prelude.h")
m=(-DRS3D_NV2A_PROJECTION_REUSE_DEMAND=1 -DRS3D_NV2A_PROFILE=1 -DRS3D_NV2A_DETAIL_PROFILE=1)
for lane in ref measured;do
 x=();entry=xbox_pr_reference;clip=xbox_pr_reference_clip
 if [[ $lane == measured ]];then x=("${m[@]}");entry=xbox_ModernSubmitDraws;clip=xbox_ModernClipTriangle;fi
 nxdk-cc "${f[@]}" "${x[@]}" -Dxbox_ModernSubmitDraws=$entry -Dxbox_ModernClipTriangle=$clip -c "$r/src/xbox/modern_submit.c" -o "$o/$lane.obj"
 nxdk-cc "${f[@]}" "${x[@]}" -Dxbox_ModernClipTriangle=$clip -c "$r/src/xbox/modern_clip.c" -o "$o/$lane-clip.obj"
done
nxdk-cc "${f[@]}" -c "$b/src/xbox/modern_state.c" -o "$o/state.obj"
nxdk-cc "${f[@]}" "${m[@]}" -c "$h/native.c" -o "$o/main.obj"
cat >"$o/Makefile" <<MAKEFILE
XBE_TITLE = Projection_Reuse_Demand
GEN_XISO = projection-demand.iso
LDFLAGS += -map:"$o/fixture.map"
include \$(NXDK_DIR)/Makefile
MAKEFILE
make -C "$o" "OBJS=$o/main.obj $o/ref.obj $o/ref-clip.obj $o/measured.obj $o/measured-clip.obj $o/state.obj"
