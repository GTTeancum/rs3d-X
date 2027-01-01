#!/usr/bin/env bash
# Isolated fixture only. No title, game files, original media or SDK mutation.
set -euo pipefail
r=$(cd "$(dirname "$0")/../../.."&&pwd);o=${1:?new output directory}
mkdir -p "$o";o=$(cd "$o"&&pwd);: "${NXDK_DIR:?select pinned NXDK}"
if [[ -n ${RS3D_TEST_BASE_TREE:-} ]];then base="$RS3D_TEST_BASE_TREE";else base="$r";fi
cp "$r/tests/xbox/scissor-workload-ab/native.c" "$o/main.c"
python3 -B "$r/tests/xbox/scissor-workload-ab/prepare.py" "$base/src/xbox/nv2a_draw.c" "$o/nv2a_draw.c"
if [[ -n ${RS3D_TEST_GENERIC_SHADER_INCLUDES:-} ]];then
 cp "$RS3D_TEST_GENERIC_SHADER_INCLUDES"/tl_*.inl "$o/";
else
 cp "$base/src/xbox/"tl_*.cg "$o/"
 printf 'include $(NXDK_DIR)/Makefile\n' >"$o/Makefile"
 mapfile -t shaders < <(find "$o" -name 'tl_*.cg' -printf '%f\n' | sed -E 's/\.(vs|ps)\.cg$/.inl/' | sort)
 make -C "$o" -j2 "${shaders[@]}"
fi
flags=(-std=gnu23 -O2 -fno-strict-aliasing -fwrapv -DRE_STANDALONE -DRE_MODERN_RENDERER -DRS3D_NV2A_REUSE_RASTER_SCISSOR=1 -DRS3D_NV2A_ARENA_DMA=1
 -DRS3D_NV2A_PACKET_BATCH=1 -DRS3D_NV2A_STATE_CACHE=1 -DRS3D_NV2A_PACKED_VERTEX=1 -DRS3D_FAST_FINITE=1 -DRS3D_NV2A_INLINE_FINITE_BITS=1
 -I"$r/src" -I"$base/src/s30/include" -I"$base/third_party/bgfx/include" -I"$base/src" -I"$base/types" -I"$o" -include "$base/src/re/prelude.h")
nxdk-cc "${flags[@]}" -c "$o/nv2a_draw.c" -o "$o/draw.obj"
nxdk-cc "${flags[@]}" -c "$o/main.c" -o "$o/main.obj"
cat >"$o/Makefile" <<MK
XBE_TITLE = Scissor_Matched_AB
GEN_XISO = scissor-workload-ab.iso
LDFLAGS += -map:"$o/fixture.map"
include \$(NXDK_DIR)/Makefile
MK
keep=();while IFS= read -r -d '' lib;do keep+=(-o "$lib");done < <(find "$NXDK_DIR/lib" -type f -name '*.lib' -print0)
keep+=(-o "$NXDK_DIR/tools/extract-xiso/build/extract-xiso" -o "$NXDK_DIR/tools/cxbe/cxbe")
make --no-print-directory -C "$o" "${keep[@]}" "OBJS=$o/main.obj $o/draw.obj" scissor-workload-ab.iso
sha256sum "$o/scissor-workload-ab.iso";grep -E '_xbox_scissor_ab_(receipt|failure|times)' "$o/fixture.map"
