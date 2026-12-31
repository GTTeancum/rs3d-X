#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
out=$1
mkdir -p "$out"
out=$(cd "$out" && pwd)
cp "$root/src/xbox/pcm_device.c" "$root/src/xbox/timer_imports.c" "$out/"
cp "$root/tests/xbox/pcm_fixture.c" "$out/main.c"
cat > "$out/Makefile" <<MAKEFILE
XBE_TITLE = Native_PCM_Fixture
NXDK_SDL = y
GEN_XISO = pcm-fixture.iso
SRCS = $out/main.c $out/pcm_device.c $out/timer_imports.c
CFLAGS += -std=gnu23 -O2 -DRE_STANDALONE -I"$root/src" -I"$root/types" -I\$(NXDK_DIR)/lib/winapi/winmm -include "$root/src/re/prelude.h"
LDFLAGS += -map:"$out/fixture.map"
include \$(NXDK_DIR)/Makefile
MAKEFILE
make -C "$out" -j6
