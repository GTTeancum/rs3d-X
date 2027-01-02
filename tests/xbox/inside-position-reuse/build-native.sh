#!/usr/bin/env bash
set -euo pipefail
h=$(cd "$(dirname "$0")"&&pwd);s=$(cd "$h/../../.."&&pwd);r=${RS3D_TEST_BASE_TREE:-$s};o=${1:?new output directory};mkdir -p "$o";o=$(cd "$o"&&pwd);tr -d '\r' <"$NXDK_DIR/bin/nxdk-cc" >"$o/nxdk-cc-local";cc(){ bash "$o/nxdk-cc-local" "$@"; };f=(-std=gnu23 -O2 -fwrapv -fno-strict-aliasing -DRE_STANDALONE -DRE_MODERN_RENDERER -DRS3D_NV2A_COMPACT_QUEUE=1 -DRS3D_SUBMIT_DIRECT_STAGE=1 -DRS3D_FAST_FINITE=1 -DRS3D_FAST_CLAMP=1 -DRS3D_NV2A_INLINE_FINITE_BITS=1 -DRS3D_NV2A_DEFER_CLIP_COLOR=1 -I"$s/src" -I"$r/src/s30/include" -I"$r/third_party/bgfx/include" -I"$r/src" -I"$r/types" -include "$r/src/re/prelude.h");[[ ${HD720:-1} != 1 ]]||f+=(-DRS3D_NV2A_NATIVE_HD720=1);g=(-DRS3D_NV2A_INSIDE_POSITION_REUSE=1)
cc "${f[@]}" -c "$r/src/xbox/modern_clip.c" -o "$o/reference.obj";cc "${f[@]}" "${g[@]}" -c "$s/src/xbox/modern_clip.c" -o "$o/plain.obj";cc "${f[@]}" "${g[@]}" -c "$s/src/xbox/inside_position_reuse.c" -o "$o/body.obj";cc "${f[@]}" "${g[@]}" -DRS3D_TEST_INSIDE_POSITION_HOOK=xip_strict_note -Dxbox_InsidePositionForRun=xbox_InsidePositionHooked -c "$s/src/xbox/inside_position_reuse.c" -o "$o/hook-native.obj";cc "${f[@]}" "${g[@]}" -DRS3D_XIP_DUAL=1 -DRS3D_XIP_HOOKED=1 -c "$h/strict.c" -o "$o/strict-native.obj";cc "${f[@]}" "${g[@]}" -c "$s/src/xbox/modern_submit.c" -o "$o/submit-native.obj";llvm-objdump -d --no-show-raw-insn "$o/body.obj" > "$o/body.asm";llvm-objdump -d --no-show-raw-insn "$o/reference.obj" > "$o/reference.asm";python3 - "$o" <<'PY'
import pathlib,sys,re,hashlib
p=pathlib.Path(sys.argv[1]);b=(p/'reference.obj').read_bytes();q=(p/'plain.obj').read_bytes(); print('canonical COFF matches ignoring only timestamp:',b[:4]+b[8:]==q[:4]+q[8:]);s=(p/'body.asm').read_text();print('candidate float opcodes',sorted(set(re.findall(r'^\s*[\da-f]+:\s+(f[a-z0-9.]+|divss|mulss|addss|subss|cvttss2si[lq]?)\b',s,re.M))));print('artifacts',[(k,(p/k).stat().st_size,hashlib.sha256((p/k).read_bytes()).hexdigest()[:12]) for k in ('reference.obj','plain.obj','body.obj','strict-native.obj')]);
PY
if [[ ${XIP_LINK:-0} == 1 ]];then cat >"$o/Makefile" <<MAKEFILE
XBE_TITLE = Inside_Position_Parity
GEN_XISO = inside-position.iso
LDFLAGS += -map:"$o/fixture.map"
include \$(NXDK_DIR)/Makefile
MAKEFILE
keep=();while IFS= read -r -d '' lib;do keep+=(-o "$lib");done < <(find "$NXDK_DIR/lib" -type f -name '*.lib' -print0)
keep+=(-o "$NXDK_DIR/tools/extract-xiso/build/extract-xiso" -o "$NXDK_DIR/tools/cxbe/cxbe")
make --no-print-directory -C "$o" "${keep[@]}" "OBJS=$o/reference.obj $o/body.obj $o/hook-native.obj $o/strict-native.obj" inside-position.iso
sha256sum "$o/inside-position.iso";grep -F _xbox_inside_position_receipt "$o/fixture.map";fi
