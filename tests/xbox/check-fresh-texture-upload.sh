#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
out=${1:?usage: check-fresh-texture-upload.sh NEW_DIRECTORY};mkdir -p "$out";out=$(cd "$out" && pwd)
cc=${CC:-clang}
flags=(-std=gnu2x -O1 -DRE_64 -DRE_STANDALONE -DNXDK -DRE_MODERN_RENDERER -DRS3D_NV2A_DETAIL_PROFILE=1 -DRS3D_DETAIL_HOST=1 -Wno-ignored-attributes -I"$root/src/s30/include" -I"$root/third_party/bgfx/include" -I"$root/src" -I"$root/types" -I"$out" -include "$root/src/re/prelude.h")
# Use the production declarations, full fence and full create/update/destroy
# functions, and actual draw admission plus the vertex arena reservation.
# Only the allocator, GPU drain and queued NV2A sampling are replaced here.
python3 - "$root/src/xbox/nv2a_draw.c" "$out/fresh_source.inc" <<'PY'
from pathlib import Path
import sys
s=Path(sys.argv[1]).read_text()
def part(start,end):
    a=s.index(start);return s[a:s.index(end,a)]
result='\n'.join((
    part('static uint32_t live_textures;','// The platform is the sole owner'),
    part('static void finish_gpu(void)','static uint32_t physical('),
    part('static bool power_of_two(','static uint32_t log2pow2('),
    part('bool xbox_NvDrawTL(','    for (uint32_t i = 0; i < count; ++i) {\n        NativeVertex *o = &upload[i];'),
    '    (void)upload; mock_submit(t); return true;\n}\n'))
Path(sys.argv[2]).write_text(result)
PY
for fresh in 0 1;do for morton in 0 1;do
    extra=()
    [[ "$fresh" == 0 ]] || extra+=(-DRS3D_NV2A_FRESH_TEXTURE_UPLOAD=1)
    [[ "$morton" == 0 ]] || extra+=(-DRS3D_NV2A_MORTON_UPLOAD=1)
    "$cc" "${flags[@]}" "${extra[@]}" "$root/tests/xbox/fresh_texture_upload_fixture.c" "$root/src/xbox/render_detail.c" -o "$out/order-$fresh-$morton"
    "$out/order-$fresh-$morton"
done;done
