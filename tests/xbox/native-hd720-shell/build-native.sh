#!/usr/bin/env bash
set -euo pipefail
r=$(cd "$(dirname "$0")/../../.."&&pwd);o=${1:?new private output};mkdir -p "$o";o=$(cd "$o"&&pwd)
b=${RS3D_TEST_BASE_TREE:-$r};h=${RS3D_TEST_HD_PRODUCTION:-$r};q=${RS3D_TEST_HD_SDK_SOURCE:-$r}
: "${NXDK_DIR:?select pinned NXDK}"
python3 -B "$q/tools/xbox/prepare-nxdk-hd720.py" "$NXDK_DIR" "$o/pbkit-hd.c"
nxdk-cc -I"$q/src" -I"$b/src" -c "$o/pbkit-hd.c" -o "$o/pbkit-hd.obj"
if [[ -n ${RS3D_TEST_GENERIC_SHADER_INCLUDES:-} ]];then
 cp "$RS3D_TEST_GENERIC_SHADER_INCLUDES"/tl_*.inl "$o/"
else
 cp "$b/src/xbox/"tl_*.cg "$o/";printf 'include $(NXDK_DIR)/Makefile\n' >"$o/Makefile"
 mapfile -t sh < <(find "$o" -name 'tl_*.cg' -printf '%f\n' | sed -E 's/\.(vs|ps)\.cg$/.inl/'|sort);make -C "$o" -j2 "${sh[@]}"
fi
flags=(-std=gnu23 -O2 -fwrapv -fno-strict-aliasing -DRE_STANDALONE -DRE_MODERN_RENDERER -DRS3D_NV2A_NATIVE_HD720=1
 -DRS3D_NV2A_STATE_CACHE=1 -DRS3D_NV2A_PACKET_BATCH=1 -DRS3D_NV2A_ARENA_DMA=1 -DRS3D_NV2A_PACKED_VERTEX=1 -DRS3D_FAST_FINITE=1 -DRS3D_NV2A_INLINE_FINITE_BITS=1
 -I"$h/src" -I"$q/src" -I"$b/src/s30/include" -I"$b/third_party/bgfx/include" -I"$b/src" -I"$b/types" -I"$o" -include "$b/src/re/prelude.h")
if [[ ${RS3D_NV2A_SHARED_SHELL_SCRATCH:-0} == 1 ]];then flags+=(-DRS3D_NV2A_SHARED_SHELL_SCRATCH=1);fi
nxdk-cc "${flags[@]}" -c "$h/src/xbox/nv2a_draw.c" -o "$o/draw.obj"
nxdk-cc "${flags[@]}" -c "$h/src/xbox/modern_device.c" -o "$o/device.obj"
nxdk-cc "${flags[@]}" -c "$r/tests/xbox/native-hd720-shell/stub.c" -o "$o/stub.obj"
nxdk-cc "${flags[@]}" -c "$r/tests/xbox/native-hd720-shell/native.c" -o "$o/main.obj"
cat >"$o/Makefile" <<MK
XBE_TITLE = Actual_HD_Shell_Ownership
GEN_XISO = native-hd720-shell.iso
LDFLAGS += -map:"$o/fixture.map"
include \$(NXDK_DIR)/Makefile
MK
keep=();while IFS= read -r -d '' lib;do keep+=(-o "$lib");done < <(find "$NXDK_DIR/lib" -type f -name '*.lib' -print0)
keep+=(-o "$NXDK_DIR/tools/extract-xiso/build/extract-xiso" -o "$NXDK_DIR/tools/cxbe/cxbe")
make --no-print-directory -C "$o" "${keep[@]}" "OBJS=$o/main.obj $o/stub.obj $o/device.obj $o/draw.obj $o/pbkit-hd.obj" native-hd720-shell.iso
sha256sum "$o/native-hd720-shell.iso";grep -E '_xbox_hd_shell_(receipt|failure|reset)' "$o/fixture.map"
