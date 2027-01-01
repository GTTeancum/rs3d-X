#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
out=${1:?usage: build-gather-math-fixture.sh NEW_OUTPUT_DIRECTORY}
mkdir -p "$out"; out=$(cd "$out" && pwd)
cp "$root/tests/xbox/gather_math_fixture.c" "$out/main.c"
cp "$root/src/xbox/legacy_x87.S" "$out/legacy_x87.S"
cat > "$out/Makefile" <<MAKEFILE
XBE_TITLE = Gather_Math_Fixture
GEN_XISO = gather-math.iso
SRCS = $out/main.c $out/legacy_x87.S
CFLAGS += -std=gnu23 -O2 -I"$root/src"
LDFLAGS += -map:"$out/fixture.map"
include \$(NXDK_DIR)/Makefile
MAKEFILE
make -C "$out" -j2
