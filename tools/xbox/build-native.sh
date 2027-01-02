#!/usr/bin/env bash
# Native 32-bit Xbox standalone build. No game asset or executable is bundled
# by this script. "none" makes a donor-free link audit, NEVER a playable XBE.
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
donor=${1:?usage: build-native.sh ORIGINAL_GOG_EXE_or_none NEW_OUTPUT [RAW_THIRD_PARTY]}
out=${2:?missing output directory}
third=${3:-"$root/third_party"}
: "${NXDK_DIR:?Set NXDK_DIR to the pinned NXDK checkout first}"
export PATH="$NXDK_DIR/bin:$PATH"
if [[ "$donor" != none ]]; then
    donor=$(realpath "$donor")
    sha=$(sha256sum "$donor" | cut -d' ' -f1)
    [[ "$sha" == 0764709692e559e9de8ed125b9c59389cda2b594339dca5f47266deb10c2d43c ]] ||
        { echo "Unsupported owner GOG donor hash: $sha" >&2; exit 1; }
fi
mkdir -p "$out"
out=$(cd "$out" && pwd)
if [[ -e "$out/build-started" ]]; then echo "Use a fresh output directory" >&2; exit 1; fi
touch "$out/build-started"
mkdir -p "$out/objects" "$out/logs" "$out/shaders" "$out/third_party"
for lib in zlib jpeg; do
    [[ -f "$third/$lib/README" ]] || { echo "Missing pinned $lib source" >&2; exit 1; }
    cp -a "$third/$lib" "$out/third_party/"
done
(cd "$out/third_party/zlib"; patch -p1 -s -i "$root/third_party/patches/zlib-1.0.9-insane.patch")
(cd "$out/third_party/jpeg"; patch -p1 -s -i "$root/third_party/patches/jpeg-6b-insane.patch")
# The original game uses gzopen through its Filio service. The Xbox CRT has
# no fdopen, so gzdopen's unsupported descriptor form must fail.
python3 - "$out/third_party/zlib/gzio.c" <<'PY'
import pathlib,sys
p=pathlib.Path(sys.argv[1]);s=p.read_text()
a='    s->file = fd < 0 ? (FILE*)g_filio->Open(path, fmode) : (FILE*)fdopen(fd, fmode);'
assert s.count(a)==1
p.write_text(s.replace(a,'    s->file = fd < 0 ? (FILE*)g_filio->Open(path, fmode) : NULL;'))
PY
cp "$root/src/xbox/"tl_*.cg "$out/shaders/"
cat > "$out/shaders/Makefile" <<MAKEFILE
include \$(NXDK_DIR)/Makefile
MAKEFILE
mapfile -t shaders < <(find "$out/shaders" -name '*.cg' -printf '%f\n' | sed -E 's/\.(vs|ps)\.cg$/.inl/' | sort)
make -C "$out/shaders" -j2 "${shaders[@]}"
(
    cd "$root"
    python3 tools/make_image.py "$donor" src "$out/re_image.S"
    # This generated COFF object contains only data, no SEH handlers.
    { printf '.def @feat.00;\n.scl 3;\n.type 0;\n.endef\n.set @feat.00, 1\n'; cat "$out/re_image.S"; } > "$out/re_image_nxdk.S"
    nxdk-cc -c -x assembler "$out/re_image_nxdk.S" -o "$out/objects/re_image.obj"
    nxdk-cc -c -x assembler-with-cpp src/xbox/legacy_x87.S -o "$out/objects/legacy_x87.obj"
    # The stock PDCLib %s scanner rejects leading whitespace, contrary to
    # MSVC/C scanf. Compile a narrowly corrected public-domain source copy
    # into the title, with the original SDK checkout left untouched.
    bash tools/xbox/prepare-nxdk-scanf.sh "$out/pdclib_scan.c"
    nxdk-cc -c -std=gnu17 -O2 "$out/pdclib_scan.c" -o "$out/objects/pdclib_scan.obj"
)
# Explicit exclusions are the non-Xbox implementations of the same native
# interfaces. Keep the original game, software mixer, and legacy source
# so every original address resolves; only supported platform routes run.
python3 - "$root" <<'PY' >"$out/source-files.txt"
from pathlib import Path
import sys
root=Path(sys.argv[1])
omit={'src/re/dllmain.c','src/re/embedded.c','src/re/libs64.c',
      'src/gsys/logwin.c','src/bgfx_glue/modern_dev.c','src/dx_glue/windowed.c'}
for p in sorted((root/'src').rglob('*.c')):
    q=p.relative_to(root);s=q.as_posix()
    if s in omit or s.endswith('.wip.c'):continue
    if q.parts[1] in {'linux','editor','s30','vr'}:continue
    if q.parts[1]=='sdl' and s!='src/sdl/registry.c':continue
    print(s)
PY
export RS_ROOT="$root" RS_OUT="$out" RS_THIRD="$out/third_party"
export RS_GOG=1
# R100/R101: exact-preserving clipping/submission optimizations default on; set each flag to 0 to compare.
export RS_LEAN_PREFLIGHT=${RS3D_NV2A_LEAN_PREFLIGHT:-1}
export RS_ARENA_DMA=${RS3D_NV2A_ARENA_DMA:-1}
# Optional CPU packet specialization only; every native attribute offset stays.
export RS_OFFSET_SPAN=${RS3D_NV2A_OFFSET_SPAN:-0}
export RS_SCISSOR_BYTES=${RS3D_NV2A_INLINE_SCISSOR_BYTES:-0}
# Xbox defaults to the existing console frontend, without changing PC gameplay tuning.
export RS_N64_FRONTEND=${RS3D_N64_FRONTEND:-1}
# Lock only the retail PC distance targets (16/24); 0 restores adaptive LOD.
export RS_STOCK_MAX_DRAW_DISTANCE=${RS3D_STOCK_MAX_DRAW_DISTANCE:-1}
# Comparison builds can retain the original serialized vertex upload.
export RS_GATHER_TL_CARRY=${RS3D_NV2A_GATHER_TL_CARRY:-0}
export RS_SERIAL_RENDER=${RS3D_NV2A_SERIAL:-0}
export RS_COMMON_PLANE_STOP=${RS3D_NV2A_COMMON_PLANE_STOP:-1}
# Renderer comparison and timing; the validated state cache is default.
export RS_STATE_CACHE=${RS3D_NV2A_STATE_CACHE:-1}
# Optional exact single-bit-scan calculation of swizzled dimensional exponents.
export RS_TEXTURE_DIM_BSR=${RS3D_NV2A_TEXTURE_DIM_BSR:-0}
export RS_TEXTURE_CLEAR_WORDS=${RS3D_NV2A_TEXTURE_CLEAR_WORDS:-0}
export RS_PACKET_BATCH=${RS3D_NV2A_PACKET_BATCH:-1}
if [[ "$RS_OFFSET_SPAN" == 1 ]] && [[ "$RS_ARENA_DMA" != 1 || "$RS_STATE_CACHE" != 1 || "$RS_PACKET_BATCH" != 1 ]];then
    echo 'Offset-span packets need the existing DMA arena, state cache and packet batch.' >&2;exit 2
fi
export RS_DRAW_COMMIT=${RS3D_NV2A_DRAW_COMMIT:-0}
# R104–R106 exact render-key comparison measured in Fest and Corellia.
export RS_DRAW_KEY_EQUAL=${RS3D_NV2A_DRAW_KEY_EQUAL:-1}
export RS_DRAW_KEY_EQUAL88=${RS3D_NV2A_DRAW_KEY_EQUAL88:-0}
if [[ "$RS_DRAW_KEY_EQUAL88" == 1 && "$RS_DRAW_KEY_EQUAL" != 1 ]];then echo "fixed-88 keys require draw key equality" >&2;exit 2;fi
export RS_SHELL_SCRATCH=${RS3D_NV2A_SHARED_SHELL_SCRATCH:-0}
export RS_HD_LAZY_FULL_SHELL=${RS3D_NV2A_HD_LAZY_FULL_SHELL:-0}
export RS_GATHER_CLIP_SIGN=${RS3D_NV2A_GATHER_CLIP_SIGN:-0}
export RS_GATHER_TERRAIN_COLOR=${RS3D_NV2A_GATHER_TERRAIN_COLOR:-0}
export RS_FAST_FINITE=${RS3D_FAST_FINITE:-1}
export RS_CLIP_RUN_FINITE=${RS3D_NV2A_CLIP_RUN_FINITE:-0}
export RS_CLIP_NORMAL_RANGE=${RS3D_NV2A_CLIP_NORMAL_RANGE:-0}
# Only successful output of the private clip arena may use the reduced native check.
export RS_CERTIFIED_CLIP_BATCH=${RS3D_NV2A_CERTIFIED_CLIP_BATCH:-0}
export RS_INLINE_FINITE_BITS=${RS3D_NV2A_INLINE_FINITE_BITS:-1}
export RS_DIRECT_STAGE=${RS3D_SUBMIT_DIRECT_STAGE:-1}
export RS_DETAIL_PROFILE=${RS3D_NV2A_DETAIL_PROFILE:-0}
export RS_PROJECTION_REUSE_DEMAND=${RS3D_NV2A_PROJECTION_REUSE_DEMAND:-0}
# Private qualified inside corners, never default without ordinary native game proof.
export RS_INSIDE_POSITION_REUSE=${RS3D_NV2A_INSIDE_POSITION_REUSE:-0}
export RS_SUBMIT_PHASES=${RS3D_NV2A_SUBMIT_PHASES:-0}
# Optional original D3D6 render-mode dithering command, off until native evidence is accepted.
export RS_GATHER_CLIP4=${RS3D_NV2A_GATHER_CLIP4:-0}
export RS_ORIGINAL_DITHER=${RS3D_NV2A_ORIGINAL_DITHER:-0}
# Optional: elide only a never-submitted allocation's first texture-upload drain.
export RS_FRESH_TEXTURE_UPLOAD=${RS3D_NV2A_FRESH_TEXTURE_UPLOAD:-0}
export RS_MORTON_UPLOAD=${RS3D_NV2A_MORTON_UPLOAD:-1}
export RS_COMPACT_QUEUE=${RS3D_NV2A_COMPACT_QUEUE:-1}
# Optional retained initial reservation only. Never a polygon or draw cap.
export RS_QUEUE_SEED=${RS3D_NV2A_QUEUE_SEED:-0}
export RS_QUEUE_DEMAND=${RS3D_NV2A_QUEUE_DEMAND:-0}
export RS_MODEL_GUARDS=${RS3D_NV2A_MODEL_GUARDS:-1}
case "$RS_QUEUE_SEED" in 0|8192|16384) ;; *) echo 'queue seed: expected 0, 8192 or 16384' >&2;exit 2;; esac
if [[ ( "$RS_QUEUE_SEED" != 0 || "$RS_QUEUE_DEMAND" == 1 ) && "$RS_COMPACT_QUEUE" != 1 ]];then
    echo 'native queue controls require compact rows' >&2;exit 2
fi
export RS_TERRAIN_KEY=${RS3D_NV2A_GATHER_TERRAIN_KEY:-1}
export RS_TERRAIN_TRI_SPECIALIZE=${RS3D_NV2A_TERRAIN_TRI_SPECIALIZE:-0}
if [[ "$RS_TERRAIN_TRI_SPECIALIZE" == 1 && ( "$RS_TERRAIN_KEY" != 1 || "$RS_COMPACT_QUEUE" != 1 ) ]];then
    echo 'terrain triangle specialization needs compact native terrain base keys' >&2;exit 2
fi
export RS_FAST_CLAMP=${RS3D_FAST_CLAMP:-1}
export RS_PACKED_VERTEX=${RS3D_NV2A_PACKED_VERTEX:-1}
# Optional 32-byte native upload. No shader change; all UV arithmetic stays original.
export RS_COMPACT_NATIVE_UV=${RS3D_NV2A_COMPACT_NATIVE_UV:-0}
if [[ "$RS_COMPACT_NATIVE_UV" == 1 && "$RS_PACKED_VERTEX" != 1 ]];then
    echo 'Compact UV needs the packed native vertex format.' >&2;exit 2
fi
export RS_SKIP_EMPTY_PLANES=${RS3D_NV2A_SKIP_EMPTY_PLANES:-1}
export RS_PROFILE=${RS3D_NV2A_PROFILE:-0}
if [[ "$RS_PROJECTION_REUSE_DEMAND" == 1 && ( "$RS_PROFILE" != 1 || "$RS_DETAIL_PROFILE" != 1 || "$RS_COMPACT_QUEUE" != 1 ) ]];then
    echo 'projection reuse demand requires compact queue + profile + detail profile' >&2;exit 2
fi
if [[ "$RS_SUBMIT_PHASES" == 1 && ( "$RS_PROFILE" != 1 || "$RS_DETAIL_PROFILE" != 1 ) ]];then
    echo 'Submit phases require explicit RS3D_NV2A_PROFILE=1 and RS3D_NV2A_DETAIL_PROFILE=1.' >&2;exit 2
fi
# Passive CPU time in six exact display phases; no changes to waits or presentation.
export RS_PRESENT_PHASES=${RS3D_NV2A_PRESENT_PHASES:-0}
if [[ "$RS_PRESENT_PHASES" == 1 ]];then export RS_DETAIL_PROFILE=1 RS_PROFILE=1;fi
export RS_TERRAIN_SORT_DEMAND=${RS3D_NV2A_TERRAIN_SORT_DEMAND:-0}
if [[ "$RS_TERRAIN_SORT_DEMAND" == 1 ]];then export RS_DETAIL_PROFILE=1 RS_PROFILE=1;fi
export RS_TERRAIN_KEY_DEMAND=${RS3D_NV2A_TERRAIN_KEY_DEMAND:-0}
export RS_TERRAIN_RUN_DEMAND=${RS3D_NV2A_TERRAIN_RUN_DEMAND:-0}
if [[ "$RS_TERRAIN_RUN_DEMAND" == 1 && "$RS_TERRAIN_KEY_DEMAND" != 1 ]];then
    echo 'terrain run demand needs terrain key demand' >&2;exit 2
fi
if [[ "$RS_TERRAIN_KEY_DEMAND" == 1 ]];then
    [[ "$RS_TERRAIN_KEY" == 1 && "$RS_COMPACT_QUEUE" == 1 ]] || { echo 'terrain key demand needs compact queue and actual terrain base keys' >&2;exit 2; }
    export RS_DETAIL_PROFILE=1 RS_PROFILE=1
fi
# Path-only diagnostic uses the existing detailed/silent profile boundary.
export RS_DEFER_CLIP_COLOR=${RS3D_NV2A_DEFER_CLIP_COLOR:-1}
export RS_CLIP_UNCHANGED_PLANE=${RS3D_NV2A_CLIP_UNCHANGED_PLANE:-0}
export RS_CLIP_COUNTS=${RS3D_NV2A_CLIP_COUNTS:-0}
if [[ "$RS_INSIDE_POSITION_REUSE" == 1 && ( "$RS_COMPACT_QUEUE" != 1 || "$RS_FAST_FINITE" != 1 || "$RS_INLINE_FINITE_BITS" != 1 || "$RS_FAST_CLAMP" != 1 || "$RS_DEFER_CLIP_COLOR" != 1 || "$RS_CLIP_RUN_FINITE" == 1 || "$RS_CLIP_NORMAL_RANGE" == 1 || "$RS_PROJECTION_REUSE_DEMAND" == 1 || "$RS_CLIP_COUNTS" == 1 ) ]];then
    echo 'Inside-position reuse requires the stock compact finite/clamp/deferred-color clip shape, not clip observers or alternate predicate modes.' >&2;exit 2
fi
if [[ "$RS_CLIP_COUNTS" == 1 ]];then export RS_DETAIL_PROFILE=1 RS_PROFILE=1;fi
export RS_WIDE_TL_COPY=${RS3D_NV2A_GATHER_WIDE_TL_COPY:-0}
export RS_TEXTURE_PUSH_DIRECT=${RS3D_NV2A_TEXTURE_PUSH_DIRECT:-0}
# Optional credit for a strictly proven completed previous scanout; never turns off GPU waits.
export RS_PRESENT_CREDIT=${RS3D_NV2A_PRESENT_CREDIT:-0}
# Experimental stock A8R8G8B8 final-present SRCCOPY; generic copies/fences stay unchanged.
export RS_FINAL_SHOW_BLIT=${RS3D_NV2A_FINAL_SHOW_BLIT:-0}
export RS_XID_NO_WAIT=${RS3D_XID_NO_WAIT:-0}
export RS_PROJECTED_COPY=${RS3D_NV2A_INLINE_PROJECTED_COPY:-0}
# Optional exact Xbox CPU-side material staging; native update ordering stays unchanged.
export RS_BORROW_RGBA=${RS3D_NV2A_BORROW_RGBA:-0}
export RS_PALETTE_LUT=${RS3D_NV2A_PALETTE_LUT:-0}
export RS_PALETTE_STORAGE=${RS3D_NV2A_PALETTE_STORAGE:-0}
export RS_NATIVE_INDEX8=${RS3D_NV2A_NATIVE_INDEX8:-0}
# Read-only 30-flip demand for already-valid identical window state.
export RS_NATIVE_HD=${RS3D_NV2A_NATIVE_HD720:-0}
export RS_HW_PROFILE=${RS3D_XBOX_HW_PROFILE:-0}
export RS_HW_PROFILE_FRAMES=${RS3D_XBOX_HW_PROFILE_FRAMES:-900}
case "$RS_HW_PROFILE" in 0|1) ;; *) echo 'HW profile expected 0 or 1' >&2; exit 2;; esac
if [[ "$RS_HW_PROFILE" == 1 && "$RS_NATIVE_HD" != 1 ]];then
    echo 'HW profile currently requires native 720p coverage' >&2; exit 2
fi
if [[ "$RS_HW_PROFILE_FRAMES" =~ ^[0-9]+$ ]] && (( RS_HW_PROFILE_FRAMES>=60 && RS_HW_PROFILE_FRAMES<=1800 )); then :; else echo 'HW profile frames expected 60..1800' >&2; exit 2; fi

export RS_DEFER_PRESENT=${RS3D_NV2A_DEFER_AUTHORED_PRESENT:-0}
if [[ "$RS_NATIVE_HD" == 1 ]];then
    [[ "$RS_DEFER_PRESENT" == 0 && "$RS_PRESENT_CREDIT" == 0 && "$RS_FINAL_SHOW_BLIT" == 0 ]] || { echo 'HD direct surface ownership requires no 480p presentation override.' >&2;exit 2; }
    python3 "$root/tools/xbox/prepare-nxdk-hd720.py" "$NXDK_DIR" "$out/pbkit-native-hd720.c"
    hwpflags=()
    if [[ "$RS_HW_PROFILE" == 1 ]];then hwpflags+=(-DRS3D_XBOX_HW_PROFILE=1);fi
    nxdk-cc "${hwpflags[@]}" -I"$root/src" -c "$out/pbkit-native-hd720.c" -o "$out/objects/pbkit-native-hd720.obj"
fi
if [[ "$RS_DEFER_PRESENT" == 1 ]]; then
    [[ "$RS_SERIAL_RENDER" == 0 && "$RS_FRESH_TEXTURE_UPLOAD" == 0 && "$RS_PRESENT_CREDIT" == 0 && "$RS_FINAL_SHOW_BLIT" == 0 ]] || { echo "Deferred authored present needs unmodified final quad, VBlank and texture fences." >&2; exit 2; }
    python3 "$root/tools/xbox/prepare-nxdk-present-receipt.py" "$NXDK_DIR" "$out/pbkit-present-receipt.c"
    nxdk-cc -I"$root/src" -c "$out/pbkit-present-receipt.c" -o "$out/objects/pbkit-present-receipt.obj"
fi
export RS_SCISSOR_DEMAND=${RS3D_NV2A_SCISSOR_DEMAND:-0}
# Reuse the 17 NV097 window methods only within the same proven raster state lifetime.
export RS_SCISSOR_REUSE=${RS3D_NV2A_REUSE_RASTER_SCISSOR:-0}
if [[ "$RS_SCISSOR_REUSE" == 1 && "$RS_STATE_CACHE" != 1 ]];then
    echo 'Scissor reuse needs the ordinary raster cache.' >&2;exit 2
fi
if [[ "$RS_SCISSOR_DEMAND" == 1 ]];then
    [[ "$RS_STATE_CACHE" == 1 ]] || { echo "Scissor demand needs the ordinary state cache." >&2; exit 2; }
    export RS_DETAIL_PROFILE=1 RS_PROFILE=1
fi
# This optional private test mode uses the title's own SoundCard=FALSE
# setting and an isolated settings filename; it never plays any game music.
export RS_SILENT=${RS3D_BOOT_SILENT:-0}
# A private opt-in synthetic gamepad replay is separate from physical input.
export RS_REPLAY=${RS3D_TEST_PAD_REPLAY:-0}
# Optional original objective/tally/save witness. May be used with ordinary
# controller input and no replay; never enable game audio in this private test.
export RS_PROGRESS=${RS3D_TEST_PROGRESS:-0}
if [[ "$RS_PROGRESS" == 1 && ( "$RS_SILENT" != 1 || "$RS_N64_FRONTEND" != 1 ) ]]; then
    echo "Progress proof requires RS3D_BOOT_SILENT=1 and RS3D_N64_FRONTEND=1" >&2; exit 1
fi
if [[ ( "$RS_REPLAY" == 1 || "$RS_PROFILE" == 1 ) && "$RS_SILENT" != 1 ]]; then
    echo "Private replay and profiling require RS3D_BOOT_SILENT=1" >&2; exit 1
fi
(
    cd "$root"
    xargs -P "${JOBS:-6}" -I{} bash -c '
        set -e
        f="$1"; o=${f//\//_}; o=${o%.c}
        flags=(-std=gnu23 -O2 -fno-strict-aliasing -fwrapv -DRE_STANDALONE -DRE_MODERN_RENDERER -DRE_GOG
            -Isrc/s30/include -Ithird_party/bgfx/include -Isrc -Itypes -I"$RS_THIRD/zlib" -I"$RS_THIRD/jpeg"
            -I"$RS_OUT/shaders" -I"$NXDK_DIR/lib/winapi/winmm" -I"$NXDK_DIR/lib/sdl/SDL2/include"
            -I"$NXDK_DIR/lib/usb/libusbohci/inc" -I"$NXDK_DIR/lib/usb/libusbohci_xbox"
            -DUSBH_USE_EXTERNAL_CONFIG=\"usbh_config_xbox.h\" -include src/re/prelude.h)
        if [[ "$RS_SILENT" == 1 ]]; then flags+=(-DRS3D_BOOT_SILENT=1); fi
        if [[ "$RS_N64_FRONTEND" == 1 ]]; then flags+=(-DRS3D_N64_FRONTEND=1); fi
        if [[ "$RS_STOCK_MAX_DRAW_DISTANCE" == 1 ]]; then flags+=(-DRS3D_STOCK_MAX_DRAW_DISTANCE=1); fi
        if [[ "$RS_GATHER_TL_CARRY" == 1 ]];then flags+=(-DRS3D_NV2A_GATHER_TL_CARRY=1);fi
        if [[ "$RS_SERIAL_RENDER" == 1 ]]; then flags+=(-DRS3D_NV2A_SERIAL=1); fi
        if [[ "$RS_COMMON_PLANE_STOP" == 1 ]]; then flags+=(-DRS3D_NV2A_COMMON_PLANE_STOP=1); fi
        if [[ "$RS_STATE_CACHE" == 1 ]]; then flags+=(-DRS3D_NV2A_STATE_CACHE=1); fi
        if [[ "$RS_TEXTURE_DIM_BSR" == 1 ]]; then flags+=(-DRS3D_NV2A_TEXTURE_DIM_BSR=1); fi
        if [[ "$RS_TEXTURE_CLEAR_WORDS" == 1 ]];then flags+=(-DRS3D_NV2A_TEXTURE_CLEAR_WORDS=1);fi
        if [[ "$RS_PACKET_BATCH" == 1 ]]; then flags+=(-DRS3D_NV2A_PACKET_BATCH=1); fi
        if [[ "$RS_DRAW_COMMIT" == 1 ]]; then flags+=(-DRS3D_NV2A_DRAW_COMMIT=1); fi
        if [[ "$RS_DRAW_KEY_EQUAL" == 1 ]]; then flags+=(-DRS3D_NV2A_DRAW_KEY_EQUAL=1); fi
        if [[ "$RS_DRAW_KEY_EQUAL88" == 1 ]];then flags+=(-DRS3D_NV2A_DRAW_KEY_EQUAL88=1);fi
        if [[ "$RS_NATIVE_HD" == 1 && "$RS_HD_LAZY_FULL_SHELL" == 1 ]];then flags+=(-DRS3D_NV2A_HD_LAZY_FULL_SHELL=1);fi
        if [[ "$RS_SHELL_SCRATCH" == 1 ]]; then flags+=(-DRS3D_NV2A_SHARED_SHELL_SCRATCH=1); fi
        if [[ "$RS_GATHER_CLIP_SIGN" == 1 ]]; then flags+=(-DRS3D_NV2A_GATHER_CLIP_SIGN=1); fi
        if [[ "$RS_GATHER_TERRAIN_COLOR" == 1 ]]; then flags+=(-DRS3D_NV2A_GATHER_TERRAIN_COLOR=1); fi
        if [[ "$RS_FAST_FINITE" == 1 ]]; then flags+=(-DRS3D_FAST_FINITE=1); fi
        if [[ "$RS_CLIP_RUN_FINITE" == 1 ]];then flags+=(-DRS3D_NV2A_CLIP_RUN_FINITE=1);fi
        if [[ "$RS_CLIP_NORMAL_RANGE" == 1 ]];then flags+=(-DRS3D_NV2A_CLIP_NORMAL_RANGE=1);fi
        if [[ "$RS_CERTIFIED_CLIP_BATCH" == 1 ]]; then flags+=(-DRS3D_NV2A_CERTIFIED_CLIP_BATCH=1); fi
        if [[ "$RS_INLINE_FINITE_BITS" == 1 ]]; then flags+=(-DRS3D_NV2A_INLINE_FINITE_BITS=1); fi
        if [[ "$RS_DIRECT_STAGE" == 1 ]]; then flags+=(-DRS3D_SUBMIT_DIRECT_STAGE=1); fi
        if [[ "$RS_GATHER_CLIP4" == 1 ]]; then flags+=(-DRS3D_NV2A_GATHER_CLIP4=1); fi
        if [[ "$RS_ORIGINAL_DITHER" == 1 ]]; then flags+=(-DRS3D_NV2A_ORIGINAL_DITHER=1); fi
        if [[ "$RS_DETAIL_PROFILE" == 1 ]]; then flags+=(-DRS3D_NV2A_DETAIL_PROFILE=1); fi
        if [[ "$RS_INSIDE_POSITION_REUSE" == 1 ]];then flags+=(-DRS3D_NV2A_INSIDE_POSITION_REUSE=1);fi
        if [[ "$RS_PROJECTION_REUSE_DEMAND" == 1 ]];then flags+=(-DRS3D_NV2A_PROJECTION_REUSE_DEMAND=1);fi
        if [[ "$RS_SUBMIT_PHASES" == 1 ]]; then flags+=(-DRS3D_NV2A_SUBMIT_PHASES=1); fi
        if [[ "$RS_DEFER_CLIP_COLOR" == 1 ]];then flags+=(-DRS3D_NV2A_DEFER_CLIP_COLOR=1);fi
        if [[ "$RS_CLIP_UNCHANGED_PLANE" == 1 ]];then flags+=(-DRS3D_NV2A_CLIP_UNCHANGED_PLANE=1);fi
        if [[ "$RS_CLIP_COUNTS" == 1 ]];then flags+=(-DRS3D_NV2A_CLIP_COUNTS=1);fi
        if [[ "$RS_PRESENT_PHASES" == 1 ]];then flags+=(-DRS3D_NV2A_PRESENT_PHASES=1);fi
        if [[ "$RS_FRESH_TEXTURE_UPLOAD" == 1 ]]; then flags+=(-DRS3D_NV2A_FRESH_TEXTURE_UPLOAD=1); fi
        if [[ "$RS_MORTON_UPLOAD" == 1 ]]; then flags+=(-DRS3D_NV2A_MORTON_UPLOAD=1); fi
        if [[ "$RS_COMPACT_QUEUE" == 1 ]]; then flags+=(-DRS3D_NV2A_COMPACT_QUEUE=1); fi
        if [[ "$RS_QUEUE_SEED" != 0 ]]; then flags+=("-DRS3D_NV2A_QUEUE_SEED=$RS_QUEUE_SEED"); fi
        if [[ "$RS_QUEUE_DEMAND" == 1 ]]; then flags+=(-DRS3D_NV2A_QUEUE_DEMAND=1); fi
        if [[ "$RS_MODEL_GUARDS" == 1 ]]; then flags+=(-DRS3D_NV2A_MODEL_GUARDS=1); fi
        if [[ "$RS_TERRAIN_KEY" == 1 ]]; then flags+=(-DRS3D_NV2A_GATHER_TERRAIN_KEY=1); fi
        if [[ "$RS_TERRAIN_TRI_SPECIALIZE" == 1 ]];then flags+=(-DRS3D_NV2A_TERRAIN_TRI_SPECIALIZE=1);fi
        if [[ "$RS_TERRAIN_SORT_DEMAND" == 1 ]];then flags+=(-DRS3D_NV2A_TERRAIN_SORT_DEMAND=1);fi
        if [[ "$RS_TERRAIN_KEY_DEMAND" == 1 ]];then flags+=(-DRS3D_NV2A_TERRAIN_KEY_DEMAND=1);fi
        if [[ "$RS_TERRAIN_RUN_DEMAND" == 1 ]];then flags+=(-DRS3D_NV2A_TERRAIN_RUN_DEMAND=1);fi
        if [[ "$RS_FAST_CLAMP" == 1 ]]; then flags+=(-DRS3D_FAST_CLAMP=1); fi
        if [[ "$RS_COMPACT_NATIVE_UV" == 1 ]];then flags+=(-DRS3D_NV2A_COMPACT_NATIVE_UV=1);fi
        if [[ "$RS_PACKED_VERTEX" == 1 ]]; then flags+=(-DRS3D_NV2A_PACKED_VERTEX=1); fi
        if [[ "$RS_SKIP_EMPTY_PLANES" == 1 ]]; then flags+=(-DRS3D_NV2A_SKIP_EMPTY_PLANES=1); fi
        if [[ "$RS_PROFILE" == 1 || "$RS_DETAIL_PROFILE" == 1 ]]; then flags+=(-DRS3D_NV2A_PROFILE=1); fi
        if [[ "$RS_WIDE_TL_COPY" == 1 ]];then flags+=(-DRS3D_NV2A_GATHER_WIDE_TL_COPY=1);fi
        if [[ "$RS_TEXTURE_PUSH_DIRECT" == 1 ]]; then flags+=(-DRS3D_NV2A_TEXTURE_PUSH_DIRECT=1); fi
        if [[ "$RS_PRESENT_CREDIT" == 1 ]];then flags+=(-DRS3D_NV2A_PRESENT_CREDIT=1);fi
        if [[ "$RS_FINAL_SHOW_BLIT" == 1 ]];then flags+=(-DRS3D_NV2A_FINAL_SHOW_BLIT=1);fi
        if [[ "$RS_NATIVE_HD" == 1 ]];then flags+=(-DRS3D_NV2A_NATIVE_HD720=1);fi
        if [[ "$RS_HW_PROFILE" == 1 ]];then flags+=(-DRS3D_XBOX_HW_PROFILE=1 "-DRS3D_XBOX_HW_PROFILE_FRAMES=$RS_HW_PROFILE_FRAMES");fi
        if [[ "$RS_DEFER_PRESENT" == 1 ]];then flags+=(-DRS3D_NV2A_DEFER_AUTHORED_PRESENT=1);fi
        if [[ "$RS_XID_NO_WAIT" == 1 ]]; then flags+=(-DRS3D_XID_NO_WAIT=1); fi
        if [[ "$RS_PROJECTED_COPY" == 1 ]];then flags+=(-DRS3D_NV2A_INLINE_PROJECTED_COPY=1);fi
        if [[ "$RS_BORROW_RGBA" == 1 ]]; then flags+=(-DRS3D_NV2A_BORROW_RGBA=1); fi
        if [[ "$RS_PALETTE_LUT" == 1 ]]; then flags+=(-DRS3D_NV2A_PALETTE_LUT=1); fi
        if [[ "$RS_PALETTE_STORAGE" == 1 ]]; then flags+=(-DRS3D_NV2A_PALETTE_STORAGE=1); fi
        if [[ "$RS_NATIVE_INDEX8" == 1 ]]; then flags+=(-DRS3D_NV2A_NATIVE_INDEX8=1); fi
        if [[ "$RS_SCISSOR_DEMAND" == 1 ]];then flags+=(-DRS3D_NV2A_SCISSOR_DEMAND=1);fi
        if [[ "$RS_SCISSOR_REUSE" == 1 ]];then flags+=(-DRS3D_NV2A_REUSE_RASTER_SCISSOR=1);fi
        if [[ "$RS_LEAN_PREFLIGHT" == 1 ]]; then flags+=(-DRS3D_NV2A_LEAN_PREFLIGHT=1); fi
        if [[ "$RS_REPLAY" == 1 ]]; then flags+=(-DRS3D_TEST_PAD_REPLAY=1); fi
        if [[ "$RS_PROGRESS" == 1 ]]; then flags+=(-DRS3D_TEST_PROGRESS=1); fi
        if [[ "$RS_OFFSET_SPAN" == 1 ]];then flags+=(-DRS3D_NV2A_OFFSET_SPAN=1);fi
        if [[ "$RS_ARENA_DMA" == 1 ]]; then flags+=(-DRS3D_NV2A_ARENA_DMA=1); fi
        if [[ "$RS_SCISSOR_BYTES" == 1 ]];then flags+=(-DRS3D_NV2A_INLINE_SCISSOR_BYTES=1);fi
        nxdk-cc -c "${flags[@]}" "$f" -o "$RS_OUT/objects/$o.obj" >"$RS_OUT/logs/$o.log" 2>&1 || {
            echo "Compile failed: $f" >&2; cat "$RS_OUT/logs/$o.log" >&2; exit 1;
        }
    ' _ {} <"$out/source-files.txt"
    if [[ "$RS_REPLAY" == 1 ]]; then
        replay_progress=()
        if [[ "$RS_PROGRESS" == 1 ]]; then replay_progress+=(-DRS3D_TEST_PROGRESS=1); fi
        nxdk-cc -c -std=gnu23 -O2 -DRE_STANDALONE -DRS3D_TEST_PAD_REPLAY=1 "${replay_progress[@]}" -Isrc -Itypes -include src/re/prelude.h \
            tests/xbox/title_pad_replay.c -o "$out/objects/title_pad_replay.obj"
    fi
)
z=(adler32 crc32 deflate gzio infblock infcodes inffast inflate inftrees infutil trees zutil)
j=(jcomapi jutils jerror jmemmgr jmemnobs jdapimin jdapistd jdatasrc jdmaster jdinput jdmarker jdhuff jdphuff jdmainct jdcoefct jdpostct jddctmgr jidctfst jidctflt jidctint jdcolor jdsample jquant1 jquant2 jdmerge)
for lib in zlib jpeg; do
    if [[ "$lib" == zlib ]]; then arr=("${z[@]}"); else arr=("${j[@]}"); fi
    for f in "${arr[@]}"; do
        nxdk-cc -c -std=gnu17 -O2 -w -I"$out/third_party/$lib" "$out/third_party/$lib/$f.c" -o "$out/objects/${lib}_$f.obj"
    done
done
cat > "$out/Makefile" <<MAKEFILE
XBE_TITLE = Rogue_Squadron
NXDK_SDL = y
LDFLAGS += -errorlimit:0 -map:"$out/title.map"
include \$(NXDK_DIR)/Makefile
MAKEFILE
objects=$(printf '%s ' "$out/objects/"*.obj)
make -C "$out" "OBJS=$objects" main.exe
if [[ "$donor" == none ]]; then
    echo "Donor-free native link verified; not a launchable title. No XBE created."
else
    make -C "$out" "OBJS=$objects" bin/default.xbe
    echo "Private native XBE linked from the verified owner EXE; game data supplied separately."
fi
