#!/usr/bin/env bash
set -euo pipefail
r=$(cd "$(dirname "$0")/../../.."&&pwd);o=${1:?new private output};mkdir -p "$o";o=$(cd "$o"&&pwd)
b=${RS3D_TEST_BASE_TREE:-$r};u=${RS3D_TEST_UNMODIFIED_TEXTURE_SOURCE:-$b/src/bgfx_glue/modern_tex.c}
: "${NXDK_DIR:?select pinned NXDK}"
# u may be the baseline file without the enabled flag; default feature-guard-off
# is also equivalent; a native control/candidate COFF comparison qualifies it.
python3 -B "$b/tools/xbox/prepare-nxdk-hd720.py" "$NXDK_DIR" "$o/pbkit-hd.c"
nxdk-cc -I"$b/src" -c "$o/pbkit-hd.c" -o "$o/pbkit-hd.obj"
if [[ -n ${RS3D_TEST_GENERIC_SHADER_INCLUDES:-} ]];then cp "$RS3D_TEST_GENERIC_SHADER_INCLUDES"/tl_*.inl "$o/"
else cp "$b/src/xbox/"tl_*.cg "$o/";printf 'include $(NXDK_DIR)/Makefile\n' >"$o/Makefile"
 mapfile -t sh < <(find "$o" -name 'tl_*.cg' -printf '%f\n' | sed -E 's/\.(vs|ps)\.cg$/.inl/'|sort);make -C "$o" -j2 "${sh[@]}"
fi
f=(-std=gnu23 -O2 -fwrapv -fno-strict-aliasing -DRE_STANDALONE -DRE_MODERN_RENDERER -DRS3D_NV2A_NATIVE_HD720=1
 -DRS3D_NV2A_STATE_CACHE=1 -DRS3D_NV2A_PACKET_BATCH=1 -DRS3D_NV2A_PALETTE_STORAGE=1 -DRS3D_NV2A_MORTON_UPLOAD=1
 -DRS3D_NV2A_DRAW_COMMIT=1 -DRS3D_NV2A_ARENA_DMA=1 -DRS3D_NV2A_PACKED_VERTEX=1 -DRS3D_FAST_FINITE=1 -DRS3D_NV2A_INLINE_FINITE_BITS=1
 -I"$r/src" -I"$b/src/s30/include" -I"$b/third_party/bgfx/include" -I"$b/src" -I"$b/types" -I"$o" -include "$b/src/re/prelude.h")
n=(); for v in Init FreeAll Free Create GetSize GetFlags GetPalette RotatePalette Lock Unlock ConvertFrame GetPixelFormat Info Color Bind DestroyPending;do n+=("-Dmodern_Tex${v}=ref_modern_Tex${v}");done
nxdk-cc "${f[@]}" "${n[@]}" -c "$u" -o "$o/ref.obj"
nxdk-cc "${f[@]}" -c "$b/src/dx_glue/d3d_blit.c" -o "$o/blit.obj"
f+=(-DRS3D_NV2A_NATIVE_INDEX8=1)
nxdk-cc "${f[@]}" -c "$r/src/xbox/nv2a_draw.c" -o "$o/draw.obj"
nxdk-cc "${f[@]}" -c "$r/src/xbox/bgfx_texture.c" -o "$o/bgtex.obj"
nxdk-cc "${f[@]}" -c "$r/src/bgfx_glue/modern_tex.c" -o "$o/mat.obj"
nxdk-cc "${f[@]}" -c "$r/tests/xbox/native-index8/native.c" -o "$o/fixture.obj"
cat >"$o/Makefile" <<MK
XBE_TITLE = Real_NV2A_Indexed_Texture
GEN_XISO = native-index8.iso
LDFLAGS += -map:"$o/fixture.map"
include \$(NXDK_DIR)/Makefile
MK
keep=();while IFS= read -r -d '' lib;do keep+=(-o "$lib");done < <(find "$NXDK_DIR/lib" -type f -name '*.lib' -print0)
keep+=(-o "$NXDK_DIR/tools/extract-xiso/build/extract-xiso" -o "$NXDK_DIR/tools/cxbe/cxbe")
make --no-print-directory -C "$o" "${keep[@]}" "OBJS=$o/fixture.obj $o/ref.obj $o/mat.obj $o/blit.obj $o/bgtex.obj $o/draw.obj $o/pbkit-hd.obj" native-index8.iso
sha256sum "$o/native-index8.iso";grep -E '_xbox_index8_(receipt|failure)' "$o/fixture.map"
