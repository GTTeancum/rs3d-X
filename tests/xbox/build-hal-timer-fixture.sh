#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
out=${1:?usage: build-hal-timer-fixture.sh NEW_OUTPUT_DIRECTORY}
mkdir -p "$out"
out=$(cd "$out" && pwd)
cp "$root/src/hal/hal_hook.c" "$out/hal_hook.c"
cp "$root/tests/xbox/hal_timer_fixture.c" "$out/main.c"
cat > "$out/Makefile" <<MAKEFILE
XBE_TITLE = HAL_Timer_Fixture
GEN_XISO = timer-fixture.iso
SRCS = $out/main.c $out/hal_hook.c
CFLAGS += -std=gnu23 -O2 -fms-extensions -mms-bitfields -fwrapv -fno-strict-aliasing -DRE_STANDALONE -I"$root/src" -I"$root/types" -include "$root/src/re/prelude.h"
LDFLAGS += -map:"$out/fixture.map"
include \$(NXDK_DIR)/Makefile
MAKEFILE
make -C "$out" -j2
printf 'Native fixture built: %s/timer-fixture.iso (not executed by this script)\n' "$out"
