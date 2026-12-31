#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
out=${1:?usage: build-float-clamp-fixture.sh NEW_OUTPUT_DIRECTORY}
mkdir -p "$out"; out=$(cd "$out" && pwd)
cp "$root/tests/xbox/float_clamp_fixture.c" "$out/main.c"
cat > "$out/Makefile" <<MAKEFILE
XBE_TITLE = Float_Clamp_Fixture
GEN_XISO = float-clamp.iso
SRCS = $out/main.c
CFLAGS += -std=gnu23 -O2 -DRS3D_FAST_CLAMP=1 -I"$root/src"
LDFLAGS += -map:"$out/fixture.map"
include \$(NXDK_DIR)/Makefile
MAKEFILE
make -C "$out" -j2
