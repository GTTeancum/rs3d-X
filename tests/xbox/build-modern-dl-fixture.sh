#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
out=$1
mkdir -p "$out"
out=$(cd "$out" && pwd)
for name in nv2a_draw modern_state modern_clip modern_submit bgfx_texture modern_device; do cp "$root/src/xbox/$name.c" "$out/"; done
cp "$root/src/xbox/"tl_*.cg "$out/"
cp "$root/src/bgfx_glue/modern_tex.c" "$out/"
cp "$root/src/dx_glue/d3d_blit.c" "$out/"
cp "$root/src/hal/hmap.c" "$out/"
cp "$root/src/hal/light.c" "$out/"
cp "$root/src/hal/hal_misc.c" "$out/"
cp "$root/src/xbox/legacy_x87.S" "$out/"
cp "$root/src/bgfx_glue/modern_exec.c" "$out/"
cp "$root/src/bgfx_glue/modern_rt.c" "$out/"
cp "$root/src/bgfx_glue/modern_shade.c" "$out/"
cp "$root/tests/xbox/modern_dl_fixture.c" "$out/main.c"
carry=""
if [[ ${RS3D_NV2A_GATHER_TL_CARRY:-0} == 1 ]];then carry="-DRS3D_NV2A_GATHER_TL_CARRY=1";fi
compact=""
if [[ "${RS3D_NV2A_COMPACT_QUEUE:-0}" == 1 ]];then compact="-DRS3D_NV2A_COMPACT_QUEUE=1";fi
detail=""
detail_source=""
if [[ "${RS3D_NV2A_DETAIL_PROFILE:-0}" == 1 ]];then
  cp "$root/src/xbox/render_detail.c" "$out/"
  detail="-DRS3D_NV2A_DETAIL_PROFILE=1 -DRS3D_NV2A_PROFILE=1"
  detail_source="$out/render_detail.c"
fi
renderer_flags=""
if [[ ${RS3D_NV2A_CERTIFIED_CLIP_BATCH:-0} == 1 ]];then renderer_flags+=" -DRS3D_NV2A_CERTIFIED_CLIP_BATCH=1";fi
if [[ ${RS3D_NV2A_INLINE_FINITE_BITS:-0} == 1 ]];then renderer_flags+=" -DRS3D_NV2A_INLINE_FINITE_BITS=1";fi
if [[ ${RS3D_NV2A_COMMON_PLANE_STOP:-0} == 1 ]];then renderer_flags+=" -DRS3D_NV2A_COMMON_PLANE_STOP=1";fi
for option in RS3D_NV2A_GATHER_WIDE_TL_COPY RS3D_SUBMIT_DIRECT_STAGE RS3D_NV2A_ARENA_DMA RS3D_NV2A_MORTON_UPLOAD RS3D_NV2A_STATE_CACHE RS3D_NV2A_PACKET_BATCH RS3D_NV2A_DRAW_COMMIT RS3D_NV2A_DRAW_KEY_EQUAL RS3D_NV2A_GATHER_CLIP_SIGN RS3D_NV2A_GATHER_TERRAIN_COLOR RS3D_FAST_FINITE RS3D_FAST_CLAMP RS3D_NV2A_PACKED_VERTEX;do
  if [[ "${!option:-0}" == 1 ]];then renderer_flags+=" -D$option=1";fi
done
if [[ ${RS3D_NV2A_DRAW_KEY_EQUAL88:-0} == 1 ]];then
    [[ ${RS3D_NV2A_DRAW_KEY_EQUAL:-0} == 1 ]] || { echo "fixed-88 keys require draw key equality" >&2;exit 2; }
    renderer_flags+=" -DRS3D_NV2A_DRAW_KEY_EQUAL88=1"
fi
if [[ ${RS3D_NV2A_INLINE_SCISSOR_BYTES:-0} == 1 ]];then renderer_flags+=" -DRS3D_NV2A_INLINE_SCISSOR_BYTES=1";fi
if [[ ${RS3D_NV2A_GATHER_CLIP4:-0} == 1 ]];then renderer_flags+=" -DRS3D_NV2A_GATHER_CLIP4=1";fi
if [[ ${RS3D_NV2A_SKIP_EMPTY_PLANES:-0} == 1 ]];then renderer_flags+=" -DRS3D_NV2A_SKIP_EMPTY_PLANES=1";fi
if [[ ${RS3D_NV2A_DEFER_CLIP_COLOR:-0} == 1 ]];then renderer_flags+=" -DRS3D_NV2A_DEFER_CLIP_COLOR=1";fi
if [[ ${RS3D_NV2A_CLIP_RUN_FINITE:-0} == 1 ]];then renderer_flags+=" -DRS3D_NV2A_CLIP_RUN_FINITE=1";fi
if [[ ${RS3D_NV2A_CLIP_UNCHANGED_PLANE:-0} == 1 ]];then renderer_flags+=" -DRS3D_NV2A_CLIP_UNCHANGED_PLANE=1";fi
if [[ ${RS3D_NV2A_CLIP_NORMAL_RANGE:-0} == 1 ]];then renderer_flags+=" -DRS3D_NV2A_CLIP_NORMAL_RANGE=1";fi
if [[ ${RS3D_NV2A_GATHER_TERRAIN_KEY:-0} == 1 ]];then renderer_flags+=" -DRS3D_NV2A_GATHER_TERRAIN_KEY=1";fi
if [[ ${RS3D_NV2A_TERRAIN_TRI_SPECIALIZE:-0} == 1 ]];then
    [[ ${RS3D_NV2A_COMPACT_QUEUE:-0} == 1 && ${RS3D_NV2A_GATHER_TERRAIN_KEY:-0} == 1 ]] || { echo 'terrain triangle specialization needs compact native terrain base keys' >&2;exit 2; }
    renderer_flags+=" -DRS3D_NV2A_TERRAIN_TRI_SPECIALIZE=1"
fi
if [[ ${RS3D_NV2A_TERRAIN_SORT_DEMAND:-0} == 1 ]];then
    [[ ${RS3D_NV2A_DETAIL_PROFILE:-0} == 1 ]] || { echo 'terrain sort demand needs detail profile' >&2;exit 2; }
    renderer_flags+=" -DRS3D_NV2A_TERRAIN_SORT_DEMAND=1"
fi
if [[ ${RS3D_NV2A_TERRAIN_KEY_DEMAND:-0} == 1 ]];then
    [[ ${RS3D_NV2A_DETAIL_PROFILE:-0} == 1 && ${RS3D_NV2A_GATHER_TERRAIN_KEY:-0} == 1 && ${RS3D_NV2A_COMPACT_QUEUE:-0} == 1 ]] || { echo 'terrain key witness observer needs detail profile, terrain key and compact' >&2;exit 2; }
    renderer_flags+=" -DRS3D_NV2A_TERRAIN_KEY_DEMAND=1"
fi
if [[ ${RS3D_NV2A_TERRAIN_RUN_DEMAND:-0} == 1 ]];then
    [[ ${RS3D_NV2A_TERRAIN_KEY_DEMAND:-0} == 1 ]] || { echo 'terrain run demand needs terrain key demand' >&2;exit 2; }
    renderer_flags+=" -DRS3D_NV2A_TERRAIN_RUN_DEMAND=1"
fi
if [[ ${RS3D_TEST_TERRAIN_KEY_NATIVE:-0} == 1 ]];then
    cp "$root/tests/xbox/terrain_base_key_native.h" "$out/"
    renderer_flags+=" -DRS3D_TEST_TERRAIN_KEY_NATIVE=1"
fi
if [[ ${RS3D_NV2A_INLINE_PROJECTED_COPY:-0} == 1 ]];then renderer_flags+=" -DRS3D_NV2A_INLINE_PROJECTED_COPY=1";fi
cat > "$out/Makefile" <<MAKEFILE
XBE_TITLE = Native_DL_Fixture
GEN_XISO = modern-dl-fixture.iso
SRCS = $detail_source $out/main.c $out/nv2a_draw.c $out/modern_state.c $out/modern_clip.c $out/modern_submit.c $out/bgfx_texture.c $out/modern_tex.c $out/d3d_blit.c $out/hmap.c $out/modern_device.c $out/light.c $out/modern_exec.c $out/modern_rt.c $out/modern_shade.c $out/hal_misc.c $out/legacy_x87.S
SHADER_OBJS = tl_vs.inl tl_vertex.inl tl_texture.inl tl_modulate.inl tl_ca01.inl tl_ca02.inl tl_ca10.inl tl_ca12.inl tl_ca20.inl tl_ca21.inl tl_fog00.inl tl_fog01.inl tl_fog02.inl tl_fog10.inl tl_fog11.inl tl_fog12.inl tl_fog20.inl tl_fog21.inl tl_fog22.inl
CFLAGS += $carry $compact $detail $renderer_flags -std=gnu23 -O2 -fwrapv -fno-strict-aliasing -DRE_STANDALONE -DRE_MODERN_RENDERER -I"$root/src/s30/include" -I"$root/third_party/bgfx/include" -I"$root/src" -I"$root/types" -I"$out" -include "$root/src/re/prelude.h"
LDFLAGS += -map:"$out/fixture.map"
include \$(NXDK_DIR)/Makefile
MAKEFILE
make -C "$out" -j2
printf 'Native fixture built: %s/modern-dl-fixture.iso (not executed by this script)\n' "$out"
