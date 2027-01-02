#!/usr/bin/env bash
set -euo pipefail
h=$(cd "$(dirname "$0")"&&pwd);root=$(cd "$h/../../.."&&pwd);b=${RS3D_TEST_BASE_TREE:-$root};s=${RS3D_TEST_INSIDE_STAGE:-$root};o=${1:?new private fixture directory};mkdir -p "$o";o=$(cd "$o"&&pwd);: "${NXDK_DIR:?pinned NXDK}"
# Optionally reuse independently verified donor-free production device/driver
# objects from the HD shell fixture (must match its fixed native-HD flags).
if [[ -n ${RS3D_TEST_HD_SHELL_OBJECTS:-} ]];then
    for n in draw device stub pbkit-hd;do test -f "$RS3D_TEST_HD_SHELL_OBJECTS/$n.obj";cp "$RS3D_TEST_HD_SHELL_OBJECTS/$n.obj" "$o/$n.obj";done
else
    python3 -B "$b/tools/xbox/prepare-nxdk-hd720.py" "$NXDK_DIR" "$o/pbkit-hd.c"
    nxdk-cc -I"$b/src" -c "$o/pbkit-hd.c" -o "$o/pbkit-hd.obj"
    if [[ -n ${RS3D_TEST_GENERIC_SHADER_INCLUDES:-} ]];then cp "$RS3D_TEST_GENERIC_SHADER_INCLUDES"/tl_*.inl "$o/";else
     cp "$b/src/xbox"/tl_*.cg "$o/";printf 'include $(NXDK_DIR)/Makefile\n' > "$o/Makefile";mapfile -t sh < <(find "$o" -name 'tl_*.cg' -printf '%f\n'|sed -E 's/\.(vs|ps)\.cg$/.inl/'|sort);make -C "$o" -j2 "${sh[@]}";fi
fi
f=(-std=gnu23 -O2 -fwrapv -fno-strict-aliasing -DRE_STANDALONE -DRE_MODERN_RENDERER -DRS3D_NV2A_NATIVE_HD720=1 -DRS3D_NV2A_STATE_CACHE=1 -DRS3D_NV2A_PACKET_BATCH=1 -DRS3D_NV2A_ARENA_DMA=1 -DRS3D_NV2A_PACKED_VERTEX=1 -DRS3D_FAST_FINITE=1 -DRS3D_NV2A_INLINE_FINITE_BITS=1 -I"$s/src" -I"$b/src/s30/include" -I"$b/third_party/bgfx/include" -I"$b/src" -I"$b/types" -I"$o" -include "$b/src/re/prelude.h");if [[ -z ${RS3D_TEST_HD_SHELL_OBJECTS:-} ]];then
 nxdk-cc "${f[@]}" -c "$b/src/xbox/nv2a_draw.c" -o "$o/draw.obj";nxdk-cc "${f[@]}" -c "$b/src/xbox/modern_device.c" -o "$o/device.obj";nxdk-cc "${f[@]}" -c "$b/tests/xbox/native-hd720-shell/stub.c" -o "$o/stub.obj";fi
f+=(-DRS3D_SUBMIT_DIRECT_STAGE=1 -DRS3D_NV2A_COMPACT_QUEUE=1 -DRS3D_FAST_CLAMP=1 -DRS3D_NV2A_DEFER_CLIP_COLOR=1);new=(-DRS3D_NV2A_INSIDE_POSITION_REUSE=1)
nxdk-cc "${f[@]}" -c "$b/src/xbox/modern_state.c" -o "$o/state.obj";nxdk-cc "${f[@]}" -c "$s/src/xbox/modern_clip.c" -o "$o/clip.obj"
nxdk-cc "${f[@]}" "${new[@]}" -c "$s/src/xbox/inside_position_reuse.c" -o "$o/memo.obj"
nxdk-cc "${f[@]}" "${new[@]}" -Dxbox_InsidePositionForRun=xip_gpu_inside_hooked -DRS3D_TEST_INSIDE_POSITION_HOOK=xip_gpu_note -c "$s/src/xbox/inside_position_reuse.c" -o "$o/memo-hook.obj"
nxdk-cc "${f[@]}" "${new[@]}" -Dxbox_InsidePositionForRun=xip_gpu_inside_hooked -Dxbox_ModernSubmitDraws=xip_gpu_submit_hooked -Dxbox_NvDrawTL=xip_gpu_shadow_draw -c "$s/src/xbox/modern_submit.c" -o "$o/hook-submit.obj"
nxdk-cc "${f[@]}" -Dxbox_ModernSubmitDraws=xip_gpu_submit_ref -Dxbox_NvDrawTL=xip_gpu_draw -c "$s/src/xbox/modern_submit.c" -o "$o/ref.obj";nxdk-cc "${f[@]}" "${new[@]}" -Dxbox_ModernSubmitDraws=xip_gpu_submit_new -Dxbox_NvDrawTL=xip_gpu_draw -c "$s/src/xbox/modern_submit.c" -o "$o/new.obj"
nxdk-cc "${f[@]}" -c "$h/native.c" -o "$o/main.obj"
cat >"$o/Makefile" <<MK
XBE_TITLE = Native_HD_Shared_Corners
GEN_XISO = inside-position-gpu.iso
LDFLAGS += -map:"$o/fixture.map"
include \$(NXDK_DIR)/Makefile
MK
keep=();while IFS= read -r -d '' lib;do keep+=(-o "$lib");done < <(find "$NXDK_DIR/lib" -type f -name '*.lib' -print0);keep+=(-o "$NXDK_DIR/tools/extract-xiso/build/extract-xiso" -o "$NXDK_DIR/tools/cxbe/cxbe");make --no-print-directory -C "$o" "${keep[@]}" "OBJS=$o/main.obj $o/ref.obj $o/new.obj $o/clip.obj $o/memo.obj $o/memo-hook.obj $o/hook-submit.obj $o/state.obj $o/draw.obj $o/device.obj $o/stub.obj $o/pbkit-hd.obj" inside-position-gpu.iso
sha256sum "$o/inside-position-gpu.iso";grep '_xbox_inside_gpu_receipt' "$o/fixture.map"
