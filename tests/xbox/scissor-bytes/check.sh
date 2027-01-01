#!/usr/bin/env bash
set -euo pipefail
mode=${1:?usage: check.sh host|xbox NEW_OUTPUT};o=${2:?};mkdir -p "$o";o=$(cd "$o"&&pwd)
r=$(cd "$(dirname "$0")/../../.."&&pwd)
f=(-std=gnu23 -O2 -fwrapv -fno-strict-aliasing -DRE_STANDALONE -DRE_MODERN_RENDERER -DRS3D_NV2A_LEAN_PREFLIGHT=1
  -I"$r/src/s30/include" -I"$r/third_party/bgfx/include" -I"$r/src" -I"$r/types" -include "$r/src/re/prelude.h")
[[ ${RS3D_NV2A_ORIGINAL_DITHER:-0} != 1 ]]||f+=(-DRS3D_NV2A_ORIGINAL_DITHER=1)
case "$mode" in
 host) cc=${CC:-clang};ext=o;f+=(-DRE_64 -DNXDK -DSCISSOR_HOST=1 -Wno-ignored-attributes)
   [[ ${SANITIZE:-0} != 1 ]]||f+=(-fsanitize=address,undefined -fno-sanitize-recover=all);;
 xbox) cc=nxdk-cc;ext=obj;;*)exit 2;;
esac
objs=()
for v in Ref Opt;do
 opt=();[[ $v != Opt ]]||opt+=(-DRS3D_NV2A_INLINE_SCISSOR_BYTES=1)
 {
  printf '#include <string.h>\nextern void *scCopy%s(void*,const void*,size_t);\nextern int scCmp%s(const void*,const void*,size_t);\n#define memcpy scCopy%s\n#define memcmp scCmp%s\n' "$v" "$v" "$v" "$v"
  cat "$r/src/xbox/modern_state.c"
  # Reuse the actual device cache predicate, not a duplicate hand translation.
  sed -n '/^static bool same_raster_state(/,/^}/p' "$r/src/xbox/nv2a_draw.c"
  printf '\nbool raster%s(const XboxNvState *a,const XboxNvState *b){return same_raster_state(a,b);}\n' "$v"
  printf 'void copy%s(uint16_t *a,const uint16_t *b){xbox_CopyScissor(a,b);}\nbool equal%s(const uint16_t *a,const uint16_t *b){return xbox_EqualScissor(a,b);}\n' "$v" "$v"
 } > "$o/$v.c"
 "$cc" "${f[@]}" -ffreestanding "${opt[@]}" -Dxbox_ModernState="state$v" -Dxbox_ModernStatePreflight="pre$v" -c "$o/$v.c" -o "$o/$v.$ext"
 objs+=("$o/$v.$ext")
done
"$cc" "${f[@]}" -c "$r/tests/xbox/scissor-bytes/oracle.c" -o "$o/main.$ext";objs+=("$o/main.$ext")
if [[ $mode == host ]];then "$cc" "${f[@]}" "${objs[@]}" -lm -o "$o/check";"$o/check";else
 cat >"$o/Makefile" <<MAKEFILE
XBE_TITLE = Scissor_Bytes_Parity
GEN_XISO = scissor-bytes.iso
LDFLAGS += -map:"$o/fixture.map"
include \$(NXDK_DIR)/Makefile
MAKEFILE
 make -C "$o" "OBJS=${objs[*]}"
fi
