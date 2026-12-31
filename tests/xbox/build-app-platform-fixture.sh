#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
out=${1:?usage: build-app-platform-fixture.sh NEW_OUTPUT_DIRECTORY}
mkdir -p "$out"
out=$(cd "$out" && pwd)
cp "$root/src/xbox/app_platform.c" "$out/app_platform.c"
cp "$root/src/xbox/imports.c" "$out/imports.c"
cp "$root/tests/xbox/app_platform_fixture.c" "$out/main.c"
cat > "$out/Makefile" <<MAKEFILE
XBE_TITLE = App_Platform_Fixture
GEN_XISO = app-fixture.iso
SRCS = $out/main.c $out/app_platform.c $out/imports.c
CFLAGS += -DRE_STANDALONE -std=gnu23 -O2 -I"$root/src"
LDFLAGS += -map:"$out/fixture.map"
include \$(NXDK_DIR)/Makefile
MAKEFILE
make -C "$out" -j2
printf 'Native fixture built: %s/app-fixture.iso (not executed by this script)\n' "$out"
