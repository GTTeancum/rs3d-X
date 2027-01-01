#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
out=$1
mkdir -p "$out"
out=$(cd "$out" && pwd)
for name in nv2a_draw modern_state modern_clip modern_submit bgfx_texture; do cp "$root/src/xbox/$name.c" "$out/"; done
cp "$root/src/xbox/"tl_*.cg "$out/"
cp "$root/src/bgfx_glue/modern_tex.c" "$out/"
cp "$root/src/dx_glue/d3d_blit.c" "$out/"
cp "$root/tests/xbox/modern_texture_fixture.c" "$out/main.c"
clear_words=""
if [[ ${RS3D_NV2A_TEXTURE_CLEAR_WORDS:-0} == 1 ]];then clear_words="-DRS3D_NV2A_TEXTURE_CLEAR_WORDS=1";fi
morton=""
if [[ "${RS3D_NV2A_MORTON_UPLOAD:-0}" == 1 ]];then morton="-DRS3D_NV2A_MORTON_UPLOAD=1";fi
fresh=""
if [[ "${RS3D_NV2A_FRESH_TEXTURE_UPLOAD:-0}" == 1 ]];then fresh="-DRS3D_NV2A_FRESH_TEXTURE_UPLOAD=1";fi
order=""
if [[ "${RS3D_TEST_FRESH_TEXTURE_ORDER:-0}" == 1 ]];then order="-DRS3D_TEST_FRESH_TEXTURE_ORDER=1";fi
palette=""
if [[ "${RS3D_NV2A_PALETTE_STORAGE:-0}" == 1 ]];then palette="-DRS3D_NV2A_PALETTE_STORAGE=1";fi
cat > "$out/Makefile" <<MAKEFILE
XBE_TITLE = Original_Texture_Fixture
GEN_XISO = modern-texture-fixture.iso
SRCS = $out/main.c $out/nv2a_draw.c $out/modern_state.c $out/modern_clip.c $out/modern_submit.c $out/bgfx_texture.c $out/modern_tex.c $out/d3d_blit.c
SHADER_OBJS = tl_vs.inl tl_vertex.inl tl_texture.inl tl_modulate.inl tl_ca01.inl tl_ca02.inl tl_ca10.inl tl_ca12.inl tl_ca20.inl tl_ca21.inl tl_fog00.inl tl_fog01.inl tl_fog02.inl tl_fog10.inl tl_fog11.inl tl_fog12.inl tl_fog20.inl tl_fog21.inl tl_fog22.inl
CFLAGS += -I"$root" $clear_words $order $fresh $palette $morton -std=gnu23 -O2 -fwrapv -fno-strict-aliasing -DRE_STANDALONE -DRE_MODERN_RENDERER -I"$root/src/s30/include" -I"$root/third_party/bgfx/include" -I"$root/src" -I"$root/types" -I"$out" -include "$root/src/re/prelude.h"
LDFLAGS += -map:"$out/fixture.map"
include \$(NXDK_DIR)/Makefile
MAKEFILE
make -C "$out" -j2
printf 'Native fixture built: %s/modern-texture-fixture.iso (not executed by this script)\n' "$out"
