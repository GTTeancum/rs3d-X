#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
out=${1:?usage: build-gsys-thread-fixture.sh NEW_OUTPUT_DIRECTORY}
mkdir -p "$out"
out=$(cd "$out" && pwd)
cp "$root/src/gsys/gsys_thread.c" "$out/gsys_thread.c"
cp "$root/src/gsys/gsys_memory.c" "$out/gsys_memory.c"
cp "$root/src/xbox/global_memory.c" "$out/global_memory.c"
cp "$root/tests/xbox/gsys_thread_fixture.c" "$out/main.c"
cat > "$out/Makefile" <<MAKEFILE
XBE_TITLE = GSYS_Thread_Fixture
GEN_XISO = thread-fixture.iso
SRCS = $out/main.c $out/gsys_thread.c $out/gsys_memory.c $out/global_memory.c
CFLAGS += -std=gnu23 -O2 -fms-extensions -mms-bitfields -fwrapv -fno-strict-aliasing -DRE_STANDALONE -I"$root/src" -I"$root/types" -include "$root/src/re/prelude.h"
LDFLAGS += -map:"$out/fixture.map"
include \$(NXDK_DIR)/Makefile
MAKEFILE
make -C "$out" -j2
printf 'Native fixture built: %s/thread-fixture.iso (not executed by this script)\n' "$out"
