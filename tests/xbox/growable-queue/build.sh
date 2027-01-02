#!/usr/bin/env bash
# Make a donor-free host or Xbox proof. Never launch the emulator.
set -euo pipefail
h=$(cd "$(dirname "$0")"&&pwd);p=$(cd "$h/../../.."&&pwd);b=${RS3D_TEST_BASE_TREE:-$p}
o=${1:?usage: bash build.sh NEW_OUTPUT_DIRECTORY host-or-native};kind=${2:?}
mkdir -p "$o";o=$(cd "$o"&&pwd)
seed=${QUEUE_SEED:-16384};case "$seed" in 8192|16384);;*)exit 2;;esac
# Use the same literal functions as the title, including compact Fan, rejection
# and key ranges. Isolating these spans avoids copying private game code/media.
for arm in ref cand;do
    mkdir -p "$o/$arm"
    tree="$b";[[ $arm != cand ]]||tree="$p"
    python3 -B "$h/prepare.py" "$tree/src/bgfx_glue/modern_exec.c" "$o/$arm/queue-body.inl"
done
f=(-std=gnu23 -O2 -fwrapv -fno-strict-aliasing -ffp-contract=off -DRE_STANDALONE -DRE_MODERN_RENDERER
  -DRS3D_NV2A_COMPACT_QUEUE=1 -DRS3D_NV2A_DRAW_KEY_EQUAL=1 -DRS3D_NV2A_LEAN_PREFLIGHT=1
  -DRS3D_NV2A_NATIVE_HD720=1 -DRS3D_NV2A_INLINE_FINITE_BITS=1 -DRS3D_SUBMIT_DIRECT_STAGE=1
  -DRS3D_FAST_FINITE=1 -DRS3D_FAST_CLAMP=1 -DRS3D_NV2A_DEFER_CLIP_COLOR=1
  -I"$p/src" -I"$b/src/s30/include" -I"$b/third_party/bgfx/include" -I"$b/src" -I"$b/types"
  -include "$b/src/re/prelude.h")
if [[ $kind == host ]];then
    cc(){ "${CC:-clang}" "$@"; };f+=(-DRE_64 -DNXDK -DQUEUE_HOST -Wno-ignored-attributes);ext=o
elif [[ $kind == native ]];then
    : "${NXDK_DIR:?pinned NXDK}";cc(){ bash "$NXDK_DIR/bin/nxdk-cc" "$@"; };ext=obj
else exit 2;fi
cc "${f[@]}" -I"$o/ref" -DARM_API=queue_reference -c "$h/arm.c" -o "$o/reference.$ext"
cc "${f[@]}" -I"$o/cand" -DARM_API=queue_candidate "-DRS3D_NV2A_QUEUE_SEED=$seed" -c "$h/arm.c" -o "$o/candidate.$ext"
cc "${f[@]}" "-DEXPECTED_SEED=$seed" -c "$h/proof.c" -o "$o/main.$ext"
for src in modern_submit modern_state modern_clip;do cc "${f[@]}" -c "$b/src/xbox/$src.c" -o "$o/$src.$ext";done
if [[ $kind == host ]];then
    cc "$o"/*.o -lm -o "$o/queue-proof";"$o/queue-proof"|tee "$o/receipt.txt";exit
fi
cat >"$o/Makefile" <<MK
XBE_TITLE = Growable_Queue_Parity
GEN_XISO = queue-parity.iso
LDFLAGS += -map:"$o/fixture.map"
include \$(NXDK_DIR)/Makefile
MK
keep=();while IFS= read -r -d '' lib;do keep+=(-o "$lib");done < <(find "$NXDK_DIR/lib" -type f -name '*.lib' -print0)
keep+=(-o "$NXDK_DIR/tools/extract-xiso/build/extract-xiso" -o "$NXDK_DIR/tools/cxbe/cxbe")
make --no-print-directory -C "$o" "${keep[@]}" "OBJS=$o/main.obj $o/reference.obj $o/candidate.obj $o/modern_submit.obj $o/modern_state.obj $o/modern_clip.obj" queue-parity.iso
sha256sum "$o/queue-parity.iso";grep -F _xbox_growable_queue_receipt "$o/fixture.map"
