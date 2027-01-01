#!/usr/bin/env bash
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd);root=$(cd "$here/../../.." && pwd)
out=${1:?usage: check.sh NEW_DIRECTORY};mkdir -p "$out";out=$(cd "$out" && pwd)
python3 - "$root/src/xbox/nv2a_draw.c" "$out" <<'PY'
from pathlib import Path
import sys
s=Path(sys.argv[1]).read_text();p=Path(sys.argv[2]);a=s.index('static uint32_t log2pow2(');b=s.index('static uint32_t *texture_packet(',a)
c=s.index('#if !defined(RS3D_NV2A_DRAW_COMMIT)',b)
(p/'dimension.inc').write_text(s[a:b]);(p/'packet.inc').write_text(s[a:c])
PY
"${CC:-cc}" -std=c11 -O1 -I"$out" "$here/parity.c" -o "$out/texture-dim-parity";"$out/texture-dim-parity"
# Optional actual NXDK compiler check, separate from this host proof.
if [[ "${RS3D_CHECK_NATIVE_DIM:-0}" == 1 ]];then
  printf '#include <stdint.h>\n#define RS3D_NV2A_TEXTURE_DIM_BSR 1\n#include "dimension.inc"\nuint32_t texture_dim_codegen(uint32_t n){return log2pow2(n);}\n' > "$out/codegen.c"
  nxdk-cc -O2 -S "$out/codegen.c" -o "$out/codegen.s"
  grep -Eiq '^[[:space:]]+bsr(l)?[[:space:]]' "$out/codegen.s" && ! grep -Eiq '^[[:space:]]+(lzcnt|tzcnt)' "$out/codegen.s" || { echo "Expected Pentium III BSR, not LZCNT/TZCNT" >&2;exit 1; }
  echo 'NXDK i386: actual production helper emits BSR (not LZCNT/TZCNT).'
fi
