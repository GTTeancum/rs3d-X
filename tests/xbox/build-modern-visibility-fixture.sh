#!/usr/bin/env bash
# One image compares the original and optional source paths using real target rounding.
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
out=${1:?usage: build-modern-visibility-fixture.sh NEW_OUTPUT};mkdir -p "$out";out=$(cd "$out" && pwd)
python3 "$root/tests/xbox/prepare-visibility-native.py" "$root" "$out/fixture-source"
export RS3D_NV2A_COMPACT_QUEUE=${RS3D_NV2A_COMPACT_QUEUE:-1} RS3D_FAST_FINITE=${RS3D_FAST_FINITE:-1}
export RS3D_FAST_CLAMP=${RS3D_FAST_CLAMP:-1} RS3D_NV2A_PACKED_VERTEX=${RS3D_NV2A_PACKED_VERTEX:-1}
bash "$out/fixture-source/build-visibility.sh" "$out"
