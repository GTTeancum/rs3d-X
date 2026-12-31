#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
out=${1:?usage: build-n64-save-transaction-fixture.sh NEW_OUTPUT_DIRECTORY}
mkdir "$out"
out=$(cd "$out" && pwd)
cp "$root/src/xbox/n64_save.c" "$root/src/xbox/storage.c" "$out/"
cp "$root/tests/xbox/n64_save_transaction_fixture.c" "$out/main.c"
cat >"$out/Makefile" <<MAKEFILE
XBE_TITLE = Native_Medal_Save_Proof
GEN_XISO = medal-save-fixture.iso
SRCS = $out/main.c $out/n64_save.c $out/storage.c
CFLAGS += -std=gnu23 -O2 -DRS3D_TEST_SAVE_TRANSACTION=1 -I"$root/src"
LDFLAGS += -map:"$out/fixture.map"
include \$(NXDK_DIR)/Makefile
MAKEFILE
make -C "$out" -j2
printf 'Donor-free native fixture built: %s/medal-save-fixture.iso; not launched.\n' "$out"
