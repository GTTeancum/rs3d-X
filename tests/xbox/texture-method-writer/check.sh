#!/usr/bin/env bash
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd);root=$(cd "$here/../../.." && pwd)
out=${1:?usage: check.sh NEW_DIRECTORY};mkdir -p "$out";out=$(cd "$out" && pwd)
: "${NXDK_DIR:?Use the pinned project NXDK checkout to verify the real pbkit validator and wrappers}"
python3 - "$root" "$out" "$NXDK_DIR" <<'PY'
from pathlib import Path
import re,sys
r,o,n=map(Path,sys.argv[1:]);p=n/"lib/pbkit"
# Compile the local pinned SDK bodies, not a reimplementation of their debug behavior.
def function(text,pattern):
    m=re.search(pattern,text,re.M);assert m,pattern
    a=m.start();i=text.index("{",m.end());depth=1;j=i+1
    while depth:
        c=text[j];depth+=int(c=="{")-int(c=="}");j+=1
    return text[a:j]+"\n"
c=(p/"pbkit.c").read_text();h=(p/"pbkit_pushbuffer.h").read_text();u=(p/"pbkit_pushbuffer.c").read_text()
(o/"sdk-constants.inc").write_text(re.search(r"^#define EncodeMethod[^\n]+",c,re.M)[0]+"\n"+re.search(r"^#define SUBCH_3D\s+[^\n]+",h,re.M)[0]+"\n")
(o/"sdk-validator.inc").write_text(function(c,r"^void pb_push_to\s*\([^)]*\)"))
for fn in ("pb_push1","pb_push1_to"):
    (o/(fn+".inc")).write_text(function(u,r"^uint32_t \*"+fn+r"\s*\([^)]*\)"))
s=(r/"src/xbox/nv2a_draw.c").read_text();a=s.index("static uint32_t log2pow2(");b=s.index("#if !defined(RS3D_NV2A_DRAW_COMMIT)",a)
(o/"texture-packet.inc").write_text(s[a:b])
PY
for dbg in 0 1;do for bsr in 0 1;do
    opts=(); if [[ $dbg == 1 ]];then opts+=(-DDBG=1);fi
    if [[ $bsr == 1 ]];then opts+=(-DRS3D_NV2A_TEXTURE_DIM_BSR=1);fi
    "${CC:-cc}" -std=c11 -O2 -fno-strict-aliasing "${opts[@]}" -I"$root/src" -I"$out" "$here/parity.c" -o "$out/writer-$dbg-$bsr"
    "$out/writer-$dbg-$bsr"
done;done
