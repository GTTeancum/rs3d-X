#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
out=${1:?usage: build-nv2a-draw-fixture.sh NEW_OUTPUT_DIRECTORY}
mkdir -p "$out"
out=$(cd "$out" && pwd)
cp "$root/src/xbox/nv2a_draw.c" "$out/nv2a_draw.c"
cp "$root/src/xbox/modern_state.c" "$out/modern_state.c"
cp "$root/src/xbox/"tl_*.cg "$out/"
cp "$root/tests/xbox/nv2a_draw_fixture.c" "$out/main.c"
cat > "$out/Makefile" <<MAKEFILE
XBE_TITLE = NV2A_Draw_Fixture
GEN_XISO = nv2a-fixture.iso
SRCS = $out/main.c $out/nv2a_draw.c $out/modern_state.c
SHADER_OBJS = tl_vs.inl tl_vertex.inl tl_texture.inl tl_modulate.inl tl_ca01.inl tl_ca02.inl tl_ca10.inl tl_ca12.inl tl_ca20.inl tl_ca21.inl
CFLAGS += -std=gnu23 -O2 -DRE_STANDALONE -DRE_MODERN_RENDERER -I"$root/src/s30/include" -I"$root/third_party/bgfx/include" -I"$root/src" -I"$root/types" -I"$out" -include "$root/src/re/prelude.h"
LDFLAGS += -map:"$out/fixture.map"
include \$(NXDK_DIR)/Makefile
MAKEFILE
make -C "$out" -j2
printf 'Native fixture built: %s/nv2a-fixture.iso (not executed by this script)\n' "$out"
