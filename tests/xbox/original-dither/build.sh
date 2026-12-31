#!/usr/bin/env bash
set -euo pipefail
p=$(cd "$(dirname "$0")" && pwd);r=$(realpath "${1:?current source root}");s=$(realpath "${2:?staged isolated native option}");o=${3:?new output dir}
: "${NXDK_DIR:?}";[[ ! -e "$o" ]] || { echo "refusing existing output directory" >&2;exit 1; };mkdir -p "$o";o=$(realpath "$o")
cp "$p/main.c" "$o/main.c";cp "$s/src/xbox/modern_state.c" "$o/modern_state.c";cp "$r/src/xbox/"tl_*.cg "$o/"
python3 "$p/prepare.py" "$r" "$s" "$o"
cat > "$o/Makefile" <<MAKEFILE
XBE_TITLE = RS3D_Dither_Guest_Fixture
GEN_XISO = rs3d-dither.iso
SRCS = $o/main.c $o/nv2a_draw.c $o/modern_state.c
SHADER_OBJS = tl_vs.inl tl_vertex.inl tl_texture.inl tl_modulate.inl tl_ca01.inl tl_ca02.inl tl_ca10.inl tl_ca12.inl tl_ca20.inl tl_ca21.inl tl_fog00.inl tl_fog01.inl tl_fog02.inl tl_fog10.inl tl_fog11.inl tl_fog12.inl tl_fog20.inl tl_fog21.inl tl_fog22.inl
CFLAGS += -std=gnu23 -O2 -DRS3D_NV2A_ORIGINAL_DITHER=1 -DRS3D_NV2A_STATE_CACHE=1 -DRE_STANDALONE -DRE_MODERN_RENDERER -I"$r/src/s30/include" -I"$r/third_party/bgfx/include" -I"$s/src" -I"$r/src" -I"$r/types" -I"$o" -include "$r/src/re/prelude.h"
LDFLAGS += -map:"$o/fixture.map"
include \$(NXDK_DIR)/Makefile
MAKEFILE
make -C "$o" -j2
