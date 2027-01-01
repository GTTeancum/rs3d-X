#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
out=${1:?usage: build-gather-tl-carry-fixture.sh NEW_OUTPUT_DIRECTORY}
mkdir -p "$out"; out=$(cd "$out" && pwd)
cp "$root/tests/xbox/gather_tl_carry_fixture.c" "$out/main.c"
cat > "$out/Makefile" <<MAKEFILE
XBE_TITLE = Gather_TL_Carry_Fixture
GEN_XISO = gather-tl-carry.iso
SRCS = $out/main.c
CFLAGS += -std=gnu23 -O2 -I"$root/src"
LDFLAGS += -map:"$out/fixture.map"
include \$(NXDK_DIR)/Makefile
MAKEFILE
make -C "$out" -j2
