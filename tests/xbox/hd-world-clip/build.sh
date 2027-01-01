#!/usr/bin/env bash
# Isolated source fixture. Never fetches game data or launches Xemu. The shared
# raster_size.h must be from the exact same production HD surface adapter.
set -euo pipefail
h=$(cd "$(dirname "$0")"&&pwd);r=$(cd "$h/../../.."&&pwd);b=${RS3D_TEST_BASE_TREE:-$r};s=${RS3D_TEST_RASTER_TREE:-$r}
mode=${1:?host or xbox};o=${2:?new output directory};mkdir -p "$o";o=$(cd "$o"&&pwd)
f=(-O2 -fno-fast-math -ffp-contract=off -DRE_STANDALONE -DRE_MODERN_RENDERER -DRS3D_NV2A_COMPACT_QUEUE=1 -DRS3D_FAST_FINITE=1 -DRS3D_FAST_CLAMP=1 -DRS3D_NV2A_DEFER_CLIP_COLOR=1 -DRS3D_NV2A_LEAN_PREFLIGHT=1 -I"$r/src" -I"$s/src" -I"$b/src/s30/include" -I"$b/third_party/bgfx/include" -I"$b/src" -I"$b/types" -include "$b/src/re/prelude.h")
case $mode in
 host)cc=${CC:-clang};ext=o;f+=(-std=gnu2x -DNXDK -DRE_64 -Wno-ignored-attributes);mf=-DRS3D_HD_CLIP_HOST=1;;
 xbox) : "${NXDK_DIR:?pinned NXDK required}";cc=nxdk-cc;ext=obj;f+=(-std=gnu23);mf=;;
 *) exit 2;;
esac
for kind in sd hd ref;do flag=();entry=xbox_sd_baseline
 case $kind in hd)flag=(-DRS3D_NV2A_NATIVE_HD720=1);entry=xbox_ModernClipTriangle;;ref)flag=(-DRS3D_NV2A_NATIVE_HD720=1 -DRS3D_CLIP_REFERENCE=1);entry=xbox_hd_reference;;esac
 "$cc" "${f[@]}" "${flag[@]}" -Dxbox_ModernClipTriangle=$entry -c "$r/src/xbox/modern_clip.c" -o "$o/$kind.$ext"
done
"$cc" "${f[@]}" -DRS3D_NV2A_NATIVE_HD720=1 -c "$r/src/xbox/modern_state.c" -o "$o/hdstate.$ext"
"$cc" "${f[@]}" -Dxbox_ModernState=xbox_sd_state -Dxbox_ModernStatePreflight=xbox_sd_preflight -c "$r/src/xbox/modern_state.c" -o "$o/sdstate.$ext"
"$cc" "${f[@]}" ${mf:+"$mf"} -c "$h/directed.c" -o "$o/main.$ext"
if [[ $mode == host ]];then "$cc" "$o/main.o" "$o/sd.o" "$o/hd.o" "$o/ref.o" "$o/hdstate.o" "$o/sdstate.o" -lm -o "$o/probe";"$o/probe";exit;fi
cat >"$o/Makefile" <<MAKEFILE
XBE_TITLE = Native_HD_world_bounds
GEN_XISO = hd-world-clip.iso
LDFLAGS += -map:"$o/fixture.map"
include \$(NXDK_DIR)/Makefile
MAKEFILE
make -C "$o" "OBJS=$o/main.obj $o/sd.obj $o/hd.obj $o/ref.obj $o/hdstate.obj $o/sdstate.obj"
