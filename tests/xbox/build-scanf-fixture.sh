#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
out=${1:?usage: build-scanf-fixture.sh NEW_OUTPUT_DIRECTORY}
mkdir -p "$out"
out=$(cd "$out" && pwd)
cp "$root/tests/xbox/scanf_fixture.c" "$out/main.c"
bash "$root/tools/xbox/prepare-nxdk-scanf.sh" "$out/pdclib_scan.c"
cat > "$out/Makefile" <<MAKEFILE
XBE_TITLE = Native_Scanf
GEN_XISO = scanf-fixture.iso
SRCS = $out/main.c $out/pdclib_scan.c
CFLAGS += -std=gnu17 -O2
LDFLAGS += -map:"$out/fixture.map"
include \$(NXDK_DIR)/Makefile
MAKEFILE
make -C "$out" -j2
