#!/usr/bin/env bash
# Donor-free native pixels only. The two variants receive identical real
# accepted draws; only fixture-observed CPU eligibility chooses a variant.
set -euo pipefail
r=$(cd "$(dirname "$0")/../../.."&&pwd)
o=${1:?usage: build-raster.sh NEW_OUTPUT};mkdir -p "$o";o=$(cd "$o"&&pwd)
cp "$r/src/xbox/"tl_*.cg "$o/";cp "$r/tests/xbox/scissor-bytes/raster.c" "$o/main.c"
python3 - "$r" "$o" <<'PY'
from pathlib import Path
import re,sys
r,o=map(Path,sys.argv[1:])
dev=(r/'src/xbox/nv2a_draw.c').read_text();pat=r'(?ms)^static bool same_raster_state\([^\n]+\)\n\{\n.*?^\}'
pred=re.findall(pat,dev);assert len(pred)==1
for v in ('Ref','Opt'):
 s=('#define RS3D_NV2A_INLINE_SCISSOR_BYTES 1\n' if v=='Opt' else '')+f'#define xbox_ModernState fixtureState{v}\n'
 s+=(r/'src/xbox/modern_state.c').read_text()+'\n'+pred[0].replace('static bool same_raster_state',f'bool fixtureRaster{v}')+'\n'
 (o/f'state{v}.c').write_text(s)
dev=dev.replace(pred[0],'extern bool scissorFixturePredicate(const XboxNvState*,const XboxNvState*);\n#define same_raster_state scissorFixturePredicate')
sig='static void set_state(const XboxNvState *s)\n{'
assert dev.count(sig)==1
dev=dev.replace(sig,'extern void scissorFixtureIssue(const XboxNvState*);\n'+sig+'\n    scissorFixtureIssue(s);')
(o/'nv2a_draw.c').write_text(dev)
PY
cat >"$o/Makefile" <<MAKEFILE
XBE_TITLE = Native_Scissor_Parity
GEN_XISO = scissor-raster.iso
SRCS = $o/main.c $o/nv2a_draw.c $o/stateRef.c $o/stateOpt.c
SHADER_OBJS = tl_vs.inl tl_vertex.inl tl_texture.inl tl_modulate.inl tl_ca01.inl tl_ca02.inl tl_ca10.inl tl_ca12.inl tl_ca20.inl tl_ca21.inl tl_fog00.inl tl_fog01.inl tl_fog02.inl tl_fog10.inl tl_fog11.inl tl_fog12.inl tl_fog20.inl tl_fog21.inl tl_fog22.inl
CFLAGS += -std=gnu23 -O2 -fno-strict-aliasing -fwrapv -DRE_STANDALONE -DRE_MODERN_RENDERER -DRS3D_NV2A_STATE_CACHE=1 -DRS3D_NV2A_PACKET_BATCH=1 -DRS3D_NV2A_PACKED_VERTEX=1 -DRS3D_FAST_FINITE=1 -I"$r/src/s30/include" -I"$r/third_party/bgfx/include" -I"$r/src" -I"$r/types" -I"$o" -include "$r/src/re/prelude.h"
LDFLAGS += -map:"$o/fixture.map"
include \$(NXDK_DIR)/Makefile
MAKEFILE
make -C "$o" -j2
