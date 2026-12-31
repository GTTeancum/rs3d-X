#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
out=$1
mkdir -p "$out"
out=$(cd "$out" && pwd)
cp "$root/src/xbox/system_services.c" "$root/src/xbox/storage.c" "$out/"
cp "$root/tests/xbox/system_services_fixture.c" "$out/main.c"
cat > "$out/Makefile" <<MAKEFILE
XBE_TITLE = Native_System_Services
GEN_XISO = system-services-fixture.iso
SRCS = $out/main.c $out/system_services.c $out/storage.c
CFLAGS += -std=gnu23 -O2 -DRE_STANDALONE -I"$root/src" -I"$root/types" -include "$root/src/re/prelude.h"
LDFLAGS += -map:"$out/fixture.map"
include \$(NXDK_DIR)/Makefile
MAKEFILE
make -C "$out" -j2
