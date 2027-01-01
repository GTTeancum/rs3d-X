#!/usr/bin/env bash
set -euo pipefail
h=$(cd "$(dirname "$0")"&&pwd);s=$(cd "$h/../../.."&&pwd);b=${RS3D_TEST_BASE_TREE:-$s}
o=$(mktemp -d);trap 'rm -rf "$o"' EXIT
cc=${CC:-clang}; f=(-std=gnu2x -O2 -fwrapv -fno-strict-aliasing -fno-fast-math -DRE_STANDALONE -DRE_MODERN_RENDERER -DRE_64 -DNXDK -Wno-ignored-attributes -DRS3D_NV2A_COMPACT_QUEUE=1 -DRS3D_SUBMIT_DIRECT_STAGE=1 -DRS3D_FAST_FINITE=1 -DRS3D_FAST_CLAMP=1 -DRS3D_NV2A_DEFER_CLIP_COLOR=1 -I"$s/src" -I"$b/src/s30/include" -I"$b/third_party/bgfx/include" -I"$b/src" -I"$b/types" -I"$b/tests/xbox" -include "$b/src/re/prelude.h")
mark=(-DRS3D_NV2A_PROJECTION_REUSE_DEMAND=1 -DRS3D_NV2A_PROFILE=1 -DRS3D_NV2A_DETAIL_PROFILE=1)
"$cc" "${f[@]}" "${mark[@]}" -DRS3D_TEST_PROJECTION_REUSE_ENV=1 "$h/meter.c" -o "$o/meter"
"$o/meter"
for lane in ref direct;do
  x=();entry=rs3d_submit_ref;clip=proj_ref_clip
  if [[ $lane == direct ]];then x=("${mark[@]}");entry=projection_measured;clip=proj_measured_clip;fi
  { printf '#include <string.h>\nextern void*rs3d_submit_copy_%s(void*,const void*,size_t);\n#define memcpy rs3d_submit_copy_%s\n' "$lane" "$lane";cat "$s/src/xbox/modern_submit.c"; } >"$o/$lane.c"
  "$cc" "${f[@]}" "${x[@]}" -Dxbox_ModernSubmitDraws="$entry" -Dxbox_ModernClipTriangle="$clip" -c "$o/$lane.c" -o "$o/$lane.o"
  "$cc" "${f[@]}" "${x[@]}" -Dxbox_ModernClipTriangle="$clip" -c "$s/src/xbox/modern_clip.c" -o "$o/$lane-clip.o"
done
"$cc" "${f[@]}" "${mark[@]}" "$h/ordered.c" "$b/src/xbox/modern_state.c" "$o/ref.o" "$o/direct.o" "$o/ref-clip.o" "$o/direct-clip.o" -lm -o "$o/check"
"$o/check"
