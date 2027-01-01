#!/usr/bin/env bash
# Donor-free genuine target fixture builder; no Xemu launch.
set -euo pipefail
mode=${1:?usage: check-key88.sh host|xbox NEW_OUTPUT};out=${2:?};mkdir -p "$out";out=$(cd "$out"&&pwd)
p=$(cd "$(dirname "$0")/../.."&&pwd);common=${RS3D_TEST_PUBLIC_SOURCE_ROOT:-$p}
case "$mode" in
host)
 cc=${CC:-clang};"$cc" -std=gnu11 -O2 -fno-strict-aliasing -DRS3D_KEY88_HOST=1 -I"$p/src" -I"$common/src" "$p/tests/xbox/key88_oracle.c" -o "$out/check";"$out/check";;
xbox)
 nxdk-cc -std=gnu11 -O2 -fno-strict-aliasing -I"$p/src" -I"$common/src" -c "$p/tests/xbox/key88_oracle.c" -o "$out/main.obj"
 cat >"$out/Makefile" <<MAKEFILE
XBE_TITLE = Draw_Key88_Witness
GEN_XISO = key88.iso
LDFLAGS += -map:"$out/fixture.map"
include \$(NXDK_DIR)/Makefile
MAKEFILE
 make -C "$out" "OBJS=$out/main.obj";;
*)exit 2;;
esac
