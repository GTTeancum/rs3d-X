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
cp "$root/tests/xbox/modern_device_fixture.c" "$out/main.c"
scratch=""
if [[ "${RS3D_NV2A_SHARED_SHELL_SCRATCH:-0}" == 1 ]];then scratch="-DRS3D_NV2A_SHARED_SHELL_SCRATCH=1";fi
cat > "$out/Makefile" <<MAKEFILE
XBE_TITLE = Native_Device_Fixture
GEN_XISO = modern-device-fixture.iso
SRCS = $out/main.c $out/nv2a_draw.c $out/modern_state.c $out/modern_clip.c $out/modern_submit.c $out/bgfx_texture.c $out/modern_tex.c $out/d3d_blit.c $out/hmap.c $out/modern_device.c
SHADER_OBJS = tl_vs.inl tl_vertex.inl tl_texture.inl tl_modulate.inl tl_ca01.inl tl_ca02.inl tl_ca10.inl tl_ca12.inl tl_ca20.inl tl_ca21.inl tl_fog00.inl tl_fog01.inl tl_fog02.inl tl_fog10.inl tl_fog11.inl tl_fog12.inl tl_fog20.inl tl_fog21.inl tl_fog22.inl
CFLAGS += $scratch -std=gnu23 -O2 -fwrapv -fno-strict-aliasing -DRE_STANDALONE -DRE_MODERN_RENDERER -I"$root/src/s30/include" -I"$root/third_party/bgfx/include" -I"$root/src" -I"$root/types" -I"$out" -include "$root/src/re/prelude.h"
LDFLAGS += -map:"$out/fixture.map"
include \$(NXDK_DIR)/Makefile
MAKEFILE
make -C "$out" -j2
printf 'Native fixture built: %s/modern-device-fixture.iso (not executed by this script)\n' "$out"
