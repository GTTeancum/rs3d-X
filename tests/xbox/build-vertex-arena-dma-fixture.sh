#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
out=${1:?usage: build-vertex-arena-dma-fixture.sh NEW_OUTPUT_DIRECTORY}
mkdir -p "$out";out=$(cd "$out" && pwd)
cp "$root/tests/xbox/vertex_arena_dma_fixture.c" "$out/main.c"
cat > "$out/Makefile" <<MAKEFILE
XBE_TITLE = Vertex_Arena_DMA_Parity
GEN_XISO = vertex-dma-parity.iso
SRCS = $out/main.c
CFLAGS += -std=gnu23 -O2 -I"$root/src"
LDFLAGS += -map:"$out/fixture.map"
include \$(NXDK_DIR)/Makefile
MAKEFILE
make -C "$out"
