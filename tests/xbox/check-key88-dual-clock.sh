#!/usr/bin/env bash
# Donor-free same-image dual-clock workload. Builds an Xbox fixture but never launches an emulator.
set -euo pipefail
d=$(cd "$(dirname "$0")"&&pwd);p=$(cd "$d/../.."&&pwd)
mode=${1:?usage: check-key88-dual-clock.sh host|xbox NEW_OUTPUT};out=${2:?};mkdir -p "$out";out=$(cd "$out"&&pwd)
case "$mode" in
 host) cc=${CC:-clang};f=(-std=gnu11 -O2 -fno-strict-aliasing -DRS3D_KEY88_BENCH_HOST=1 -I"$p/src")
 "$cc" "${f[@]}" -c "$d/key88_dual_clock.c" -o "$out/main.o";"$cc" "${f[@]}" -c "$d/key88_dual_clock_arms.c" -o "$out/arms.o";"$cc" "$out/main.o" "$out/arms.o" -o "$out/bench";"$out/bench" >"$out/receipt.bin";python3 "$d/verify-key88-dual-clock.py" --host-sanity "$out/receipt.bin";;
 xbox) : "${NXDK_DIR:?NXDK checkout and nxdk-cc must be available}"; disassembler=${LLVM_OBJDUMP:-llvm-objdump}
 for f in key88_dual_clock key88_dual_clock_arms;do nxdk-cc -std=gnu11 -O2 -fno-strict-aliasing -I"$p/src" -c "$d/$f.c" -o "$out/$f.obj";"$disassembler" -dr "$out/$f.obj" >"$out/$f.dis";done
 cat >"$out/Makefile" <<MAKEFILE
XBE_TITLE = Draw_Key88_Dual_Clock
GEN_XISO = key88-dual.iso
LDFLAGS += -map:"$out/fixture.map"
include \$(NXDK_DIR)/Makefile
MAKEFILE
 make -C "$out" "OBJS=$out/key88_dual_clock.obj $out/key88_dual_clock_arms.obj"
 python3 - "$out" <<'PY'
from pathlib import Path
import re,sys
p=Path(sys.argv[1]);s=(p/'key88_dual_clock_arms.dis').read_text()
def f(n):return s.split('<_key88_bench_'+n+'>:\n',1)[1].split('\n\n',1)[0]
for n in ('old','new','floor'):
 f0=f(n);print(n,'movups',f0.count('movups'),'xorps',f0.count('xorps'),'setne',f0.count('setne'))
assert 'xorps' not in f('old') and f('new').count('movups')==10 and f('new').count('xorps')==5
core=(p/'key88_dual_clock.dis').read_text();sweeps=re.findall(r'^\w+ <(_sweep[^>]*|_sweep)>:',core,re.M);assert sweeps==['_sweep'],sweeps
sfull=core.split('<_sweep>:\n',1)[1].split('\n\n',1)[0]
assert re.search(r'calll?\s+\*',sfull),sfull
print('One common sweep; indirect comparator calls confirmed.')
PY
 grep -m1 _xbox_key88_dual_receipt "$out/fixture.map";sha256sum "$out/key88-dual.iso";;
 *)exit 2;;
esac
