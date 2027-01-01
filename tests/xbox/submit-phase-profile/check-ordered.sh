#!/usr/bin/env bash
set -eu
here=$(cd "$(dirname "$0")"&&pwd);s=$(cd "$here/../../.."&&pwd);b=${RS3D_TEST_BASE_TREE:-$s};o=$(mktemp -d);trap 'rm -rf "$o"' EXIT
cc=${CC:-clang}; common=(-std=gnu2x -O2 -fwrapv -fno-strict-aliasing -DRE_STANDALONE -DRE_MODERN_RENDERER -DRE_64 -DNXDK -Wno-ignored-attributes -DRS3D_SUBMIT_DIRECT_STAGE=1 -DRS3D_FAST_FINITE=1 -DRS3D_FAST_CLAMP=1 -I"$s/src" -I"$b/src/s30/include" -I"$b/third_party/bgfx/include" -I"$b/src" -I"$b/types" -I"$b/tests/xbox" -include "$b/src/re/prelude.h")
mark=(-DRS3D_NV2A_SUBMIT_PHASES=1 -DRS3D_NV2A_PROFILE=1 -DRS3D_NV2A_DETAIL_PROFILE=1)
for lane in ref direct;do
 x=();name=rs3d_submit_ref
 if [[ $lane == direct ]];then x=("${mark[@]}");name=phase_measured;fi
 { printf '#include <string.h>\nextern void*rs3d_submit_copy_%s(void*,const void*,size_t);\n#define memcpy rs3d_submit_copy_%s\n' "$lane" "$lane";cat "$s/src/xbox/modern_submit.c"; } >"$o/$lane.c"
 "$cc" "${common[@]}" "${x[@]}" -Dxbox_ModernSubmitDraws="$name" -c "$o/$lane.c" -o "$o/$lane.o"
done
"$cc" "${common[@]}" "${mark[@]}" "$here/ordered.c" "$b/src/xbox/modern_state.c" "$b/src/xbox/modern_clip.c" "$o/ref.o" "$o/direct.o" -lm -o "$o/check"
"$o/check"
