#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
out=$1
mkdir -p "$out"
out=$(cd "$out" && pwd)
cp "$root/src/xbox/xid_input.c" "$out/"
cp "$root/src/xbox/imports.c" "$out/"
cp "$root/src/gsys/gsys_input_di.c" "$root/src/gsys/gsys_input.c" "$root/src/gsys/gsys_ff.c" "$out/"
cp "$root/tests/xbox/gsys_input_fixture.c" "$out/main.c"
cat > "$out/Makefile" <<MAKEFILE
XBE_TITLE = Native_GSYS_Input
GEN_XISO = gsys-input-fixture.iso
SRCS = $out/main.c $out/xid_input.c $out/imports.c $out/gsys_input_di.c $out/gsys_input.c $out/gsys_ff.c
CFLAGS += -std=gnu23 -O2 -DRE_STANDALONE -I"$root/src" -I"$root/types" -I\$(NXDK_DIR)/lib/winapi/winmm -include "$root/src/re/prelude.h"
LDFLAGS += -map:"$out/fixture.map"
include \$(NXDK_DIR)/Makefile
MAKEFILE
make -C "$out" -j2
