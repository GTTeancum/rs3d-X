#!/usr/bin/env bash
# Build only, in Xbox mode. No launcher, donor, assets or emulator needed.
set -euo pipefail
mode=${1:?usage: check-modern-preflight.sh host\|xbox NEW_OUTPUT};out=${2:?};mkdir -p "$out";out=$(cd "$out" && pwd)
root=$(cd "$(dirname "$0")/../.." && pwd)
flags=(-std=gnu23 -O2 -fwrapv -fno-strict-aliasing -DRE_STANDALONE -DRE_MODERN_RENDERER -I"$root/src/s30/include" -I"$root/third_party/bgfx/include" -I"$root/src" -I"$root/types" -include "$root/src/re/prelude.h")
case "$mode" in
 host)cc=${CC:-clang};obj=o;flags+=(-DRE_64 -DNXDK -Wno-ignored-attributes);if [[ ${SANITIZE:-0} == 1 ]];then flags+=(-fsanitize=address,undefined -fno-sanitize-recover=all);fi;;
 xbox)cc=nxdk-cc;obj=obj;flags+=(-DRS3D_PREFLIGHT_GUEST=1);;
 *)exit 2;;
esac
for variant in ref direct;do
 printf '#include <string.h>\nextern void *rs3d_submit_copy_%s(void*,const void*,size_t);\n#define memcpy rs3d_submit_copy_%s\n#define xbox_ModernSubmitDraws rs3d_submit_%s\n' "$variant" "$variant" "$variant" >"$out/$variant.c"
 extra=(-DRS3D_SUBMIT_DIRECT_STAGE=1);if [[ $variant == ref ]];then echo '#define xbox_ModernState xbox_ModernStateOriginal' >>"$out/$variant.c";else extra+=(-DRS3D_NV2A_LEAN_PREFLIGHT=1);fi
 cat "$root/src/xbox/modern_submit.c" >>"$out/$variant.c";"$cc" -c "${flags[@]}" "${extra[@]}" "$out/$variant.c" -o "$out/$variant.$obj"
done
"$cc" -c "${flags[@]}" -DRS3D_FAST_FINITE=1 -DRS3D_FAST_CLAMP=1 "$root/src/xbox/modern_clip.c" -o "$out/clip.$obj"
"$cc" -c "${flags[@]}" -Dxbox_ModernState=xbox_ModernStateOriginal "$root/src/xbox/modern_state.c" -o "$out/refstate.$obj"
"$cc" -c "${flags[@]}" -DRS3D_NV2A_LEAN_PREFLIGHT=1 "$root/src/xbox/modern_state.c" -o "$out/optstate.$obj"
"$cc" -c "${flags[@]}" -DRS3D_NV2A_LEAN_PREFLIGHT=1 "$root/tests/xbox/modern_preflight_oracle.c" -o "$out/check.$obj"
"$cc" -c "${flags[@]}" -DRS3D_PREFLIGHT_FIXTURE=1 -DRS3D_HOST_ORACLE=1 "$root/tests/xbox/modern_submit_parity_fixture.c" -o "$out/order.$obj"
"$cc" -c "${flags[@]}" "$root/tests/xbox/modern_preflight_entry.c" -o "$out/main.$obj"
objects=("$out/main.$obj" "$out/check.$obj" "$out/order.$obj" "$out/clip.$obj" "$out/refstate.$obj" "$out/optstate.$obj" "$out/ref.$obj" "$out/direct.$obj")
if [[ $mode == host ]];then "$cc" "${flags[@]}" "${objects[@]}" -lm -o "$out/check";"$out/check";else
 cat >"$out/Makefile" <<MAKEFILE
XBE_TITLE = State_Preflight_Parity
GEN_XISO = state-preflight.iso
LDFLAGS += -map:"$out/fixture.map"
include \$(NXDK_DIR)/Makefile
MAKEFILE
 make -C "$out" "OBJS=${objects[*]}"
fi
