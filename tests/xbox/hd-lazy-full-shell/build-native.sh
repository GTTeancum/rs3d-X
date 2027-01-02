#!/usr/bin/env bash
# Builds donor-free paired native guests. This script never launches one.
set -euo pipefail
d=$(cd "$(dirname "$0")"&&pwd);r=$(cd "$d/../../.."&&pwd);o=${1:?new private output root};mkdir -p "$o";o=$(cd "$o"&&pwd)
b=${RS3D_TEST_BASE_TREE:-$r};h=${RS3D_TEST_HD_PRODUCTION:-$r};v=${RS3D_TEST_NATIVE_BASE:-$b}
: "${NXDK_DIR:?select pinned NXDK}"
python3 -B "$v/tools/xbox/prepare-nxdk-hd720.py" "$NXDK_DIR" "$o/pbkit-hd.c"
nxdk-cc -I"$h/src" -I"$v/src" -I"$b/src" -c "$o/pbkit-hd.c" -o "$o/pbkit-hd.obj"
if [[ -n ${RS3D_TEST_GENERIC_SHADER_INCLUDES:-} ]];then cp "$RS3D_TEST_GENERIC_SHADER_INCLUDES"/tl_*.inl "$o/"
else cp "$b/src/xbox/"tl_*.cg "$o/";printf 'include $(NXDK_DIR)/Makefile\n' >"$o/Makefile"
 mapfile -t sh < <(find "$o" -name 'tl_*.cg' -printf '%f\n' | sed -E 's/\.(vs|ps)\.cg$/.inl/'|sort);make -C "$o" -j2 "${sh[@]}";fi
flags=(-std=gnu23 -O2 -fwrapv -fno-strict-aliasing -DRE_STANDALONE -DRE_MODERN_RENDERER -DRS3D_NV2A_NATIVE_HD720=1
 -DRS3D_NV2A_STATE_CACHE=1 -DRS3D_NV2A_PACKET_BATCH=1 -DRS3D_NV2A_ARENA_DMA=1 -DRS3D_NV2A_PACKED_VERTEX=1 -DRS3D_FAST_FINITE=1 -DRS3D_NV2A_INLINE_FINITE_BITS=1
 -I"$h/src" -I"$v/src" -I"$b/src/s30/include" -I"$b/third_party/bgfx/include" -I"$b/src" -I"$b/types" -I"$o" -include "$b/src/re/prelude.h")
if [[ ${RS3D_NV2A_SHARED_SHELL_SCRATCH:-1} == 1 ]];then flags+=(-DRS3D_NV2A_SHARED_SHELL_SCRATCH=1);fi
nxdk-cc "${flags[@]}" -c "$v/src/xbox/nv2a_draw.c" -o "$o/draw.obj"
nxdk-cc "${flags[@]}" -c "$b/tests/xbox/native-hd720-shell/stub.c" -o "$o/stub.obj"
spy=(-Dxbox_NvTextureDestroy=proof_shell_destroy -Dxbox_NvTextureCreate=proof_shell_create -Dxbox_NvTextureUpdate=proof_shell_update -Dxbox_NvDrawTL=proof_shell_draw -Dxbox_NvBeginPicture=proof_shell_begin -Dxbox_NvEndExtra=proof_shell_end)
keep=();while IFS= read -r -d '' lib;do keep+=(-o "$lib");done < <(find "$NXDK_DIR/lib" -type f -name '*.lib' -print0)
keep+=(-o "$NXDK_DIR/tools/extract-xiso/build/extract-xiso" -o "$NXDK_DIR/tools/cxbe/cxbe")
for arm in control candidate pressure closefault showfault;do p="$o/$arm";mkdir -p "$p";mode=();fault=();unit="$d/native.c"
 if [[ "$arm" != control ]];then mode+=(-DRS3D_NV2A_HD_LAZY_FULL_SHELL=1);fi
 if [[ "$arm" == pressure || "$arm" == closefault || "$arm" == showfault ]];then
  unit="$d/refusal.c";id=1;if [[ "$arm" == closefault ]];then id=2;fi;if [[ "$arm" == showfault ]];then id=3;fi
  mode+=(-DRS3D_TEST_LAZY_REFUSAL=$id);fault+=(-Dxbox_NvHdShow=proof_shell_show -Dabort=proof_device_abort -Dre_Log=proof_device_log)
 fi
 nxdk-cc "${flags[@]}" "${mode[@]}" "${spy[@]}" "${fault[@]}" -c "$h/src/xbox/modern_device.c" -o "$p/device.obj"
 nxdk-cc "${flags[@]}" "${mode[@]}" -c "$unit" -o "$p/test.obj"
 cat >"$p/Makefile" <<MK
XBE_TITLE = HD_Full_Shell_Ownership
GEN_XISO = shell-lazy-full.iso
LDFLAGS += -map:"$p/proof.map"
include \$(NXDK_DIR)/Makefile
MK
 make --no-print-directory -C "$p" "${keep[@]}" "OBJS=$p/test.obj $o/stub.obj $p/device.obj $o/draw.obj $o/pbkit-hd.obj" shell-lazy-full.iso
 sha256sum "$p/shell-lazy-full.iso";grep -E '_xbox_hd_lazy_(receipt|failure|fault)' "$p/proof.map"
done
