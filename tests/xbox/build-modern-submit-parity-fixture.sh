#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
out=${1:?usage: build-modern-submit-parity-fixture.sh NEW_OUTPUT_DIRECTORY}
mkdir -p "$out";out=$(cd "$out" && pwd)
flags=(-std=gnu23 -O2 -DRE_STANDALONE -DRE_MODERN_RENDERER -I"$root/src/s30/include" -I"$root/third_party/bgfx/include" -I"$root/src" -I"$root/types" -include "$root/src/re/prelude.h")
for pass in ref direct;do
 flag="";if [[ $pass == direct ]];then flag=-DRS3D_SUBMIT_DIRECT_STAGE=1;fi
 printf '#include <string.h>\nextern void *rs3d_submit_copy_%s(void*,const void*,size_t);\n#define memcpy rs3d_submit_copy_%s\n#define xbox_ModernSubmitDraws rs3d_submit_%s\n' "$pass" "$pass" "$pass" > "$out/$pass.c"
 cat "$root/src/xbox/modern_submit.c" >>"$out/$pass.c"
 nxdk-cc -c "${flags[@]}" ${flag:+"$flag"} "$out/$pass.c" -o "$out/$pass.obj"
done
nxdk-cc -c "${flags[@]}" -DRS3D_FAST_FINITE=1 -DRS3D_FAST_CLAMP=1 "$root/src/xbox/modern_clip.c" -o "$out/clip.obj"
nxdk-cc -c "${flags[@]}" "$root/src/xbox/modern_state.c" -o "$out/state.obj"
nxdk-cc -c "${flags[@]}" "$root/tests/xbox/modern_submit_parity_fixture.c" -o "$out/main.obj"
cat > "$out/Makefile" <<MAKEFILE
XBE_TITLE = Ordered_Submission_Parity
GEN_XISO = submit-parity.iso
LDFLAGS += -map:"$out/fixture.map"
include \$(NXDK_DIR)/Makefile
MAKEFILE
make -C "$out" "OBJS=$out/main.obj $out/clip.obj $out/state.obj $out/ref.obj $out/direct.obj"
