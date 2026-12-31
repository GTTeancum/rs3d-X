#!/usr/bin/env bash
# Compile and link only: no game executable, BIOS or runtime needed.
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
for opt in -O0 -O2; do
    for name in alias_impl alias_call; do
        nxdk-cc -std=gnu23 "$opt" -ffunction-sections -DRE_STANDALONE -I"$root/src" \
            -c "$root/tests/xbox/$name.c" -o "$out/$name.obj"
    done
    llvm-readobj --symbols "$out/alias_impl.obj" > "$out/symbols"
    python3 - "$out/symbols" <<'PY'
import re
import sys
symbols = {}
for block in open(sys.argv[1]).read().split("Symbol {"):
    name = re.search(r"^    Name: (.+)$", block, re.M)
    value = re.search(r"^    Value: (\d+)$", block, re.M)
    section = re.search(r"^    Section: .+ \((\d+)\)$", block, re.M)
    storage = re.search(r"^    StorageClass: (\w+) ", block, re.M)
    if name and value and section and storage:
        symbols[name[1]] = (int(section[1]), int(value[1]), storage[1])
pairs = [
    ('re_fn_0x00001000', '_fixture_cdecl'),
    ('re_fn_0x00002000', '_fixture_stdcall@4'),
    ('re_fn_0x00003000', '@fixture_fastcall@8'),
    ('re_fn_0x00004000', '_fixture_thiscall'),
]
for alias, target in pairs:
    assert symbols[alias][2] == 'External', (alias, symbols[alias])
    assert symbols[alias][:2] == symbols[target][:2], (alias, target, symbols)
PY
    lld-link /machine:x86 /subsystem:native /entry:fixture_entry /nodefaultlib \
        /safeseh:no /opt:ref "/out:$out/fixture.exe" "/map:$out/fixture.map" \
        "$out/alias_impl.obj" "$out/alias_call.obj"
    for addr in 1000 2000 3000 4000; do
        grep -q "re_fn_0x0000$addr" "$out/fixture.map"
    done
    printf '%s: four exact linker aliases and cross-object references verified\n' "$opt"
done
