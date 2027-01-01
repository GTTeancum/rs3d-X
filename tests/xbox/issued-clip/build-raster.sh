#!/usr/bin/env bash
# Compile one isolated native image, containing both the old and private
# issued submission producers. No donor resources, title binaries or launch.
set -euo pipefail
o=${1:?usage: build-raster.sh NEW_OUTPUT};mkdir -p "$o";o=$(cd "$o"&&pwd)
r=$(cd "$(dirname "$0")/../../.."&&pwd)
for n in nv2a_draw modern_submit modern_clip modern_state;do cp "$r/src/xbox/$n.c" "$o/$n.c";done
printf '#undef RS3D_NV2A_CERTIFIED_CLIP_BATCH\n#define xbox_ModernSubmitDraws xbox_ModernSubmitReference\n' >"$o/ref.c"
cat "$r/src/xbox/modern_submit.c" >> "$o/ref.c"
cp "$r/src/xbox/"tl_*.cg "$o/";cp "$r/tests/xbox/issued-clip/raster.c" "$o/main.c"
cat > "$o/Makefile" <<MAKEFILE
XBE_TITLE = Native_Clipped_Packet_Parity
GEN_XISO = issued-clip-raster.iso
SRCS = $o/main.c $o/nv2a_draw.c $o/modern_submit.c $o/ref.c $o/modern_state.c $o/modern_clip.c
SHADER_OBJS = tl_vs.inl tl_vertex.inl tl_texture.inl tl_modulate.inl tl_ca01.inl tl_ca02.inl tl_ca10.inl tl_ca12.inl tl_ca20.inl tl_ca21.inl tl_fog00.inl tl_fog01.inl tl_fog02.inl tl_fog10.inl tl_fog11.inl tl_fog12.inl tl_fog20.inl tl_fog21.inl tl_fog22.inl
CFLAGS += -std=gnu23 -O2 -fwrapv -fno-strict-aliasing -fno-fast-math -DRE_STANDALONE -DRE_MODERN_RENDERER -DRS3D_FAST_FINITE=1 -DRS3D_NV2A_INLINE_FINITE_BITS=1 -DRS3D_FAST_CLAMP=1 -DRS3D_SUBMIT_DIRECT_STAGE=1 -DRS3D_NV2A_CERTIFIED_CLIP_BATCH=1 -DRS3D_NV2A_PACKED_VERTEX=1 -I"$r/src/s30/include" -I"$r/third_party/bgfx/include" -I"$r/src" -I"$r/types" -I"$o" -include "$r/src/re/prelude.h"
LDFLAGS += -map:"$o/fixture.map"
include \$(NXDK_DIR)/Makefile
MAKEFILE
make -C "$o" -j2
