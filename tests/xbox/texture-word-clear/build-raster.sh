#!/usr/bin/env bash
# Build only. No donor, title image or emulator needed.
set -euo pipefail
r=$(cd "$(dirname "$0")/../../.."&&pwd);o=${1:?usage: build-raster.sh NEW_OUTPUT}
mkdir -p "$o";o=$(cd "$o"&&pwd);cp "$r/src/xbox/"tl_*.cg "$o/";cp "$r/tests/xbox/texture-word-clear/raster.c" "$o/main.c"
python3 - "$r/src/xbox/nv2a_draw.c" "$o/nv2a_draw.c" <<'PY'
from pathlib import Path
import sys
p,o=map(Path,sys.argv[1:]);s=p.read_text()
use='    if(!xbox_TryZeroTextureWords(memory,(size_t)pitch*height))'
assert s.count(use)==1
o.write_text(s.replace(use,'    extern bool wordClearFixture(void*,size_t);\n    if(!wordClearFixture(memory,(size_t)pitch*height))'))
PY
cat >"$o/Makefile" <<MAKEFILE
XBE_TITLE = Texture_Clear_Parity
GEN_XISO = texture-word-clear.iso
SRCS = $o/main.c $o/nv2a_draw.c
SHADER_OBJS = tl_vs.inl tl_vertex.inl tl_texture.inl tl_modulate.inl tl_ca01.inl tl_ca02.inl tl_ca10.inl tl_ca12.inl tl_ca20.inl tl_ca21.inl tl_fog00.inl tl_fog01.inl tl_fog02.inl tl_fog10.inl tl_fog11.inl tl_fog12.inl tl_fog20.inl tl_fog21.inl tl_fog22.inl
CFLAGS += -std=gnu23 -O2 -fno-strict-aliasing -fwrapv -DRE_STANDALONE -DRE_MODERN_RENDERER -DRS3D_NV2A_TEXTURE_CLEAR_WORDS=1 -DRS3D_NV2A_MORTON_UPLOAD=1 -DRS3D_NV2A_STATE_CACHE=1 -DRS3D_NV2A_PACKET_BATCH=1 -DRS3D_NV2A_PACKED_VERTEX=1 -DRS3D_FAST_FINITE=1 -I"$r/src/s30/include" -I"$r/third_party/bgfx/include" -I"$r/src" -I"$r/types" -I"$o" -include "$r/src/re/prelude.h"
LDFLAGS += -map:"$o/fixture.map"
include \$(NXDK_DIR)/Makefile
MAKEFILE
make -C "$o" -j2
