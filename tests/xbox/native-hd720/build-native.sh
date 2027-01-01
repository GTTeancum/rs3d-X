#!/usr/bin/env bash
# Build only, no guest, game/media/BIOS or EEPROM input. Isolated SDK wrapper.
set -euo pipefail
r=$(cd "$(dirname "$0")/../../.."&&pwd);o=${1:?new output directory}
mkdir -p "$o";o=$(cd "$o"&&pwd);: "${NXDK_DIR:?select pinned NXDK}"
b=${RS3D_TEST_BASE_TREE:-$r}
cp "$r/tests/xbox/native-hd720/native.c" "$o/main.c"
python3 -B "$r/tests/xbox/native-hd720/prepare-draw.py" "$b/src/xbox/nv2a_draw.c" "$o/nv2a_draw.c"
python3 -B "$r/tools/xbox/prepare-nxdk-hd720.py" "$NXDK_DIR" "$o/private-pbkit.c"
nxdk-cc -I"$r/src" -I"$b/src" -c "$o/private-pbkit.c" -o "$o/private-pbkit.obj"
if [[ -n ${RS3D_TEST_GENERIC_SHADER_INCLUDES:-} ]];then
 cp "$RS3D_TEST_GENERIC_SHADER_INCLUDES"/tl_*.inl "$o/";
else
 cp "$b/src/xbox/"tl_*.cg "$o/"
 printf 'include $(NXDK_DIR)/Makefile\n' >"$o/Makefile"
 mapfile -t shaders < <(find "$o" -name 'tl_*.cg' -printf '%f\n' | sed -E 's/\.(vs|ps)\.cg$/.inl/' | sort)
 make -C "$o" -j2 "${shaders[@]}"
fi
flags=(-std=gnu23 -O2 -fno-strict-aliasing -fwrapv -DRE_STANDALONE -DRE_MODERN_RENDERER
 -DRS3D_NV2A_PACKET_BATCH=1 -DRS3D_NV2A_STATE_CACHE=1 -DRS3D_NV2A_ARENA_DMA=1 -DRS3D_NV2A_PACKED_VERTEX=1 -DRS3D_FAST_FINITE=1 -DRS3D_NV2A_INLINE_FINITE_BITS=1
 -I"$r/src" -I"$b/src/s30/include" -I"$b/third_party/bgfx/include" -I"$b/src" -I"$b/types" -I"$o" -include "$b/src/re/prelude.h")
nxdk-cc "${flags[@]}" -c "$o/nv2a_draw.c" -o "$o/draw.obj"
nxdk-cc "${flags[@]}" -c "$o/main.c" -o "$o/main.obj"
cat >"$o/Makefile" <<MK
XBE_TITLE = Native_HD720_Stock64
GEN_XISO = native-hd720.iso
LDFLAGS += -map:"$o/fixture.map"
include \$(NXDK_DIR)/Makefile
MK
keep=();while IFS= read -r -d '' lib;do keep+=(-o "$lib");done < <(find "$NXDK_DIR/lib" -type f -name '*.lib' -print0)
keep+=(-o "$NXDK_DIR/tools/extract-xiso/build/extract-xiso" -o "$NXDK_DIR/tools/cxbe/cxbe")
make --no-print-directory -C "$o" "${keep[@]}" "OBJS=$o/main.obj $o/draw.obj $o/private-pbkit.obj" native-hd720.iso
sha256sum "$o/native-hd720.iso";grep -E '_xbox_hd720_(receipt|failure|trace)' "$o/fixture.map"
