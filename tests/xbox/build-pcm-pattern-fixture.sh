#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
out=${1:?usage: build-pcm-pattern-fixture.sh NEW_OUTPUT_DIRECTORY}
mkdir -p "$out"; out=$(cd "$out" && pwd)
cp "$root/src/xbox/pcm_device.c" "$out/"
cp "$root/tests/xbox/pcm_pattern_fixture.c" "$out/main.c"
analog_source=""
if [[ "${RS3D_XEMU_ANALOG_PCM:-0}" == 1 ]]; then
    "$root/tools/xbox/prepare-nxdk-analog-pcm.sh" "$out/audio_analog.c"
    analog_source="$out/audio_analog.c"
fi
cat > "$out/Makefile" <<MAKEFILE
XBE_TITLE = Native_PCM_Pattern
NXDK_SDL = y
GEN_XISO = pcm-pattern.iso
SRCS = $out/main.c $out/pcm_device.c $analog_source
CFLAGS += -std=gnu23 -O2 -DRE_STANDALONE -DRS3D_PCM_PATTERN_FIXTURE=1 -I"$root/src" -I"$root/types" -I\$(NXDK_DIR)/lib/winapi/winmm -include "$root/src/re/prelude.h"
LDFLAGS += -map:"$out/fixture.map"
include \$(NXDK_DIR)/Makefile
MAKEFILE
make -C "$out" -j2
