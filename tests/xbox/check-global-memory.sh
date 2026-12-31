#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT

# Generic bounded allocation contract; runs without any game files.
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover=all \
    -DRS3D_XBOX_MEMORY_TEST -I"$root/src" "$root/src/xbox/global_memory.c" \
    "$root/tests/xbox/global_memory_test.c" -o "$out/host-test"
"$out/host-test"

# Actual GSYS translation unit and the native adapter, with their native ABI.
common=(-std=gnu23 -O2 -fms-extensions -mms-bitfields -fwrapv -fno-strict-aliasing
    -DRE_STANDALONE -I"$root/src" -I"$root/types" -include "$root/src/re/prelude.h")
nxdk-cc "${common[@]}" -c "$root/src/gsys/gsys_memory.c" -o "$out/gsys.obj"
nxdk-cc "${common[@]}" -c "$root/src/xbox/global_memory.c" -o "$out/platform.obj"
llvm-nm --undefined-only "$out/gsys.obj" > "$out/gsys-undefined"
llvm-nm --defined-only "$out/platform.obj" > "$out/platform-defined"
for symbol in '_GlobalAlloc@8' '_GlobalLock@4' '_GlobalUnlock@4' '_GlobalFree@4'; do
    grep -Fq "$symbol" "$out/gsys-undefined"
    grep -Fq "$symbol" "$out/platform-defined"
done
# Distinct native lock, never an oversized cast into original GSYS state.
llvm-nm -n "$out/gsys.obj" > "$out/gsys-symbols"
grep -Eq '^00000000 B _g_GsysMem$' "$out/gsys-symbols"
grep -Eq '^00000034 b _xbox_GsysCS$' "$out/gsys-symbols"
printf 'Native GSYS and heap adapter compile with matching calling conventions\n'

# These original standalone variables now own native critical sections too.
for spec in gsys_file:g_FileLock gsys_resource:g_ResCS gsys_input_di:g_KeyCharCS; do
    source=${spec%:*}
    symbol=${spec#*:}
    nxdk-cc "${common[@]}" -c "$root/src/gsys/$source.c" -o "$out/$source.obj"
    llvm-nm --defined-only "$out/$source.obj" > "$out/$source.symbols"
    grep -Eq "^[0-9A-Fa-f]+ B _${symbol}$" "$out/$source.symbols"
done
printf 'Native file, resource and input lock-owning units compile\n'
