#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
out=$1
mkdir -p "$out"
out=$(cd "$out" && pwd)
cp "$root/src/xbox/xid_input.c" "$out/"
cp "$root/tests/xbox/xid_input_fixture.c" "$out/main.c"
cat > "$out/Makefile" <<MAKEFILE
XBE_TITLE = Native_XID_Input
GEN_XISO = xid-input-fixture.iso
SRCS = $out/main.c $out/xid_input.c
CFLAGS += -std=gnu23 -O2 -DRE_STANDALONE -I"$root/src" -I"$root/types" -include "$root/src/re/prelude.h"
LDFLAGS += -map:"$out/fixture.map"
include \$(NXDK_DIR)/Makefile
MAKEFILE
make -C "$out" -j2
