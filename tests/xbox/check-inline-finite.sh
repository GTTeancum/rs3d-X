#!/usr/bin/env bash
# This is a compile/test action only. Never launches Xemu or accesses title files.
set -euo pipefail
mode=${1:?usage: check-inline-finite.sh host|xbox NEW_OUTPUT};o=${2:?};mkdir -p "$o";o=$(cd "$o"&&pwd)
r=$(cd "$(dirname "$0")/../.."&&pwd)
f=(-std=gnu23 -O2 -fwrapv -fno-strict-aliasing -DRE_STANDALONE -DRE_MODERN_RENDERER -I"$o" -I"$r/src/s30/include" -I"$r/third_party/bgfx/include" -I"$r/src" -I"$r/types" -include "$r/src/re/prelude.h")
case "$mode" in
 host) cc=${CC:-clang}; ext=o;f+=(-DRE_64 -DNXDK -Wno-ignored-attributes);if [[ ${SANITIZE:-0} == 1 ]];then f+=(-fsanitize=address,undefined -fno-sanitize-recover=all);fi
    if [[ ${DEEP:-0} == 1 ]];then f+=(-DRS3D_FINITE_HOST_DEEP=1);fi;;
 xbox) cc=nxdk-cc;ext=obj;f+=(-DRS3D_FINITE_ON_XBOX=1);;
 *) exit 2;;
esac
awk '/^static uint32_t rng;$/ {on=1} /^static void finish\(/ {on=0} on{print}' "$r/tests/xbox/modern_clip_parity_fixture.c" >"$o/clip_inputs.inc"
grep -q '^static void inputs(' "$o/clip_inputs.inc"
probes=()
for m in math libc inline;do
 extflags=();[[ $m == math ]]||extflags+=(-DRS3D_FAST_FINITE=1);[[ $m != inline ]]||extflags+=(-DRS3D_NV2A_INLINE_FINITE_BITS=1)
 "$cc" "${f[@]}" "${extflags[@]}" -ffreestanding -DRS3D_PROBE_NAME="bits_$m" -c "$r/tests/xbox/inline_finite_probe.c" -o "$o/$m.$ext"
 probes+=("$o/$m.$ext")
done
for m in Libc Inline;do
 extflags=(-DRS3D_FAST_FINITE=1 -DRS3D_FAST_CLAMP=1);[[ $m != Inline ]]||extflags+=(-DRS3D_NV2A_INLINE_FINITE_BITS=1)
 "$cc" "${f[@]}" "${extflags[@]}" -ffreestanding -Dxbox_ModernClipTriangle="xbox_Clip$m" -c "$r/src/xbox/modern_clip.c" -o "$o/clip_$m.$ext"
done
"$cc" "${f[@]}" -c "$r/tests/xbox/inline_finite_oracle.c" -o "$o/main.$ext"
objects=("$o/main.$ext" "${probes[@]}" "$o/clip_Libc.$ext" "$o/clip_Inline.$ext")
if [[ $mode == host ]];then "$cc" "${f[@]}" "${objects[@]}" -lm -o "$o/check"; "$o/check";else
 cat >"$o/Makefile" <<MAKEFILE
XBE_TITLE = Finite_Bitcopy_Same_Image
GEN_XISO = finite-bitcopy.iso
LDFLAGS += -map:"$o/fixture.map"
include \$(NXDK_DIR)/Makefile
MAKEFILE
 make -C "$o" "OBJS=${objects[*]}"
fi
