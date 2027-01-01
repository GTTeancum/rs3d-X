#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
out=${1:?usage: build-nv2a-draw-fixture.sh NEW_OUTPUT_DIRECTORY}
mkdir -p "$out"
out=$(cd "$out" && pwd)
cp "$root/src/xbox/nv2a_draw.c" "$out/nv2a_draw.c"
cp "$root/src/xbox/modern_state.c" "$out/modern_state.c"
cp "$root/src/xbox/modern_clip.c" "$out/modern_clip.c"
cp "$root/src/xbox/modern_submit.c" "$out/modern_submit.c"
cp "$root/src/xbox/"tl_*.cg "$out/"
cp "$root/tests/xbox/nv2a_draw_fixture.c" "$out/main.c"
arena_dma=""
if [[ "${RS3D_NV2A_ARENA_DMA:-0}" == 1 ]]; then arena_dma="-DRS3D_NV2A_ARENA_DMA=1"; fi
cache=""
if [[ "${RS3D_NV2A_STATE_CACHE:-0}" == 1 ]]; then cache="-DRS3D_NV2A_STATE_CACHE=1"; fi
batch=""
if [[ "${RS3D_NV2A_PACKET_BATCH:-0}" == 1 ]]; then batch="-DRS3D_NV2A_PACKET_BATCH=1"; fi
if [[ "${RS3D_NV2A_DRAW_COMMIT:-0}" == 1 ]]; then batch+=" -DRS3D_NV2A_DRAW_COMMIT=1"; fi
finite=""
if [[ "${RS3D_FAST_FINITE:-0}" == 1 ]]; then finite="-DRS3D_FAST_FINITE=1"; fi
if [[ "${RS3D_NV2A_INLINE_FINITE_BITS:-0}" == 1 ]];then finite+=" -DRS3D_NV2A_INLINE_FINITE_BITS=1";fi
packed=""
if [[ "${RS3D_NV2A_PACKED_VERTEX:-0}" == 1 ]]; then packed="-DRS3D_NV2A_PACKED_VERTEX=1"; fi
cat > "$out/Makefile" <<MAKEFILE
XBE_TITLE = NV2A_Draw_Fixture
GEN_XISO = nv2a-fixture.iso
SRCS = $out/main.c $out/nv2a_draw.c $out/modern_state.c $out/modern_clip.c $out/modern_submit.c
SHADER_OBJS = tl_vs.inl tl_vertex.inl tl_texture.inl tl_modulate.inl tl_ca01.inl tl_ca02.inl tl_ca10.inl tl_ca12.inl tl_ca20.inl tl_ca21.inl tl_fog00.inl tl_fog01.inl tl_fog02.inl tl_fog10.inl tl_fog11.inl tl_fog12.inl tl_fog20.inl tl_fog21.inl tl_fog22.inl
CFLAGS += $arena_dma $cache $batch $finite $packed -std=gnu23 -O2 -DRE_STANDALONE -DRE_MODERN_RENDERER -I"$root/src/s30/include" -I"$root/third_party/bgfx/include" -I"$root/src" -I"$root/types" -I"$out" -include "$root/src/re/prelude.h"
LDFLAGS += -map:"$out/fixture.map"
include \$(NXDK_DIR)/Makefile
MAKEFILE
make -C "$out" -j2
printf 'Native fixture built: %s/nv2a-fixture.iso (not executed by this script)\n' "$out"
