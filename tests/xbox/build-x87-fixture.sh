#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
out=${1:?usage: build-x87-fixture.sh NEW_OUTPUT_DIRECTORY}
mkdir -p "$out"
out=$(cd "$out" && pwd)
cp "$root/src/xbox/legacy_x87.S" "$out/legacy_x87.S"
cp "$root/tests/xbox/x87_fixture.c" "$out/main.c"
cat > "$out/Makefile" <<MAKEFILE
XBE_TITLE = CRT_X87_Fixture
GEN_XISO = x87-fixture.iso
SRCS = $out/main.c $out/legacy_x87.S
CFLAGS += -std=gnu23 -O2 -fno-builtin
LDFLAGS += -map:"$out/fixture.map"
include \$(NXDK_DIR)/Makefile
MAKEFILE
make -C "$out" -j2
printf 'Native fixture built: %s/x87-fixture.iso (not executed by this script)\n' "$out"
