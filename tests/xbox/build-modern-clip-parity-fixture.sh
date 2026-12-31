#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
out=${1:?usage: build-modern-clip-parity-fixture.sh NEW_OUTPUT_DIRECTORY}
mkdir -p "$out"; out=$(cd "$out" && pwd)
flags=(-std=gnu23 -O2 -DRE_STANDALONE -DRE_MODERN_RENDERER -I"$root/src/s30/include" -I"$root/third_party/bgfx/include" -I"$root/src" -I"$root/types" -include "$root/src/re/prelude.h")
fast=()
if [[ "${RS3D_FAST_FINITE:-0}" == 1 ]]; then fast+=(-DRS3D_FAST_FINITE=1); fi
if [[ "${RS3D_FAST_CLAMP:-0}" == 1 ]]; then fast+=(-DRS3D_FAST_CLAMP=1); fi
nxdk-cc -c "${flags[@]}" "${fast[@]}" "$root/src/xbox/modern_clip.c" -o "$out/fast.obj"
nxdk-cc -c "${flags[@]}" -DRS3D_CLIP_REFERENCE=1 -Dxbox_ModernClipTriangle=xbox_ModernClipReference "$root/src/xbox/modern_clip.c" -o "$out/reference.obj"
nxdk-cc -c "${flags[@]}" "$root/tests/xbox/modern_clip_parity_fixture.c" -o "$out/main.obj"
cat > "$out/Makefile" <<MAKEFILE
XBE_TITLE = Modern_Clip_Parity
GEN_XISO = clip-parity.iso
LDFLAGS += -map:"$out/fixture.map"
include \$(NXDK_DIR)/Makefile
MAKEFILE
make -C "$out" "OBJS=$out/main.obj $out/fast.obj $out/reference.obj"
