#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
out=$1
mkdir -p "$out"
out=$(cd "$out" && pwd)
cp "$root/src/sdl/registry.c" "$out/"
cp "$root/src/xbox/storage.c" "$out/"
cp "$root/tests/xbox/registry_fixture.c" "$out/main.c"
cat > "$out/Makefile" <<MAKEFILE
XBE_TITLE = Registry_Fixture
GEN_XISO = registry-fixture.iso
SRCS = $out/main.c $out/registry.c $out/storage.c
CFLAGS += -std=gnu23 -O2 -DRE_STANDALONE -I"$root/src" -I"$root/types" -include "$root/src/re/prelude.h" -DRS3D_REGISTRY_PATH='"E:\\\\rs3d-registry-fixture.ini"'
LDFLAGS += -map:"$out/fixture.map"
include \$(NXDK_DIR)/Makefile
MAKEFILE
make -C "$out" -j2
