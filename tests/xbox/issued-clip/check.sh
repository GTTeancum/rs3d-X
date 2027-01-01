#!/usr/bin/env bash
# Host differential or isolated native compile; this script never starts Xemu.
set -euo pipefail
mode=${1:?usage: check.sh host|xbox NEW_OUTPUT};o=${2:?};mkdir -p "$o";o=$(cd "$o"&&pwd)
r=$(cd "$(dirname "$0")/../../.."&&pwd);q="$r/tests/xbox/issued-clip"
f=(-std=gnu23 -O2 -fwrapv -fno-strict-aliasing -fno-fast-math -DRE_STANDALONE -DRE_MODERN_RENDERER
   -DRS3D_FAST_FINITE=1 -DRS3D_NV2A_INLINE_FINITE_BITS=1 -DRS3D_FAST_CLAMP=1 -DRS3D_SUBMIT_DIRECT_STAGE=1
   -I"$r/tests/xbox" -I"$r/src/s30/include" -I"$r/third_party/bgfx/include" -I"$r/src" -I"$r/types" -include "$r/src/re/prelude.h")
case "$mode" in
 host)cc=${CC:-clang};ext=o;f+=(-DRE_64 -DNXDK -Wno-ignored-attributes -DRS3D_ISSUED_HOST=1)
      if [[ ${SANITIZE:-0} == 1 ]];then f+=(-fsanitize=address,undefined -fno-sanitize-recover=all);fi;;
 xbox)cc=nxdk-cc;ext=obj;;
 *)exit 2;;
esac
objs=()
for pass in ref direct;do
 a=();if [[ $pass == direct ]];then a+=(-DRS3D_NV2A_CERTIFIED_CLIP_BATCH=1);fi
 printf '#include <string.h>\nextern void *rs3d_submit_copy_%s(void*,const void*,size_t);\n#define memcpy rs3d_submit_copy_%s\n#define xbox_ModernSubmitDraws rs3d_submit_%s\n' "$pass" "$pass" "$pass" > "$o/$pass.c"
 cat "$r/src/xbox/modern_submit.c" >> "$o/$pass.c";"$cc" "${f[@]}" "${a[@]}" -c "$o/$pass.c" -o "$o/$pass.$ext";objs+=("$o/$pass.$ext")
done
for x in "$r/src/xbox/modern_clip.c" "$r/src/xbox/modern_state.c" "$q/reference.c" "$q/checked.c" "$q/numeric.c" "$q/ordered.c";do
 n=$(basename "$x" .c);a=();if [[ $n == ordered ]];then a+=(-DRS3D_NV2A_CERTIFIED_CLIP_BATCH=1);fi
 "$cc" "${f[@]}" "${a[@]}" -c "$x" -o "$o/$n.$ext";objs+=("$o/$n.$ext")
done
if [[ $mode == host ]];then "$cc" "${f[@]}" "${objs[@]}" -lm -o "$o/check";"$o/check"
else
 cat >"$o/Makefile" <<MAKEFILE
XBE_TITLE = Prechecked_Clip_Packet_Parity
GEN_XISO = issued-clip-order.iso
LDFLAGS += -map:"$o/fixture.map"
include \$(NXDK_DIR)/Makefile
MAKEFILE
 make -C "$o" "OBJS=${objs[*]}"
fi
