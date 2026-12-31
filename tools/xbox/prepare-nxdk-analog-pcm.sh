#!/usr/bin/env bash
# Explicit analogue-only Xemu diagnostic variant of the pinned MIT HAL.
# Keeps actual analogue IOC completion; does not emulate digital audio.
set -euo pipefail
: "${NXDK_DIR:?Select the pinned NXDK checkout}"
out=${1:?usage: prepare-nxdk-analog-pcm.sh OUTPUT_C}
python3 - "$NXDK_DIR/lib/hal/audio.c" "$out" <<'PY'
import hashlib,pathlib,sys
p=pathlib.Path(sys.argv[1]);data=p.read_bytes()
if hashlib.sha256(data).hexdigest()!="6cf57fc5946c614acdae37194a03cb2b850f722e160bbcf43b84d15646b335ec":
    raise SystemExit("Unrecognized pinned NXDK audio HAL; refusing to change it.")
s=data.decode()
s=s.replace('#include <string.h>','''// RS3D private analogue-only laboratory variant, established on actual
// Xemu AC97 register receipts. No S/PDIF completion is manufactured.
// Original MIT notices above retained; not a replacement for dual-output
// physical hardware configuration.
#include <string.h>''')
a=s.index('\tif (analogInterrupt) {',s.index('static BOOLEAN __stdcall ISR'))
b=s.index('\n\n\t// If a buffer was consumed',a)
s=s[:a]+'''    if (analogInterrupt) {
        // Real BCIS is W1C and indicates a completed IOC descriptor.
        // A drained last descriptor can be followed by a new drained last
        // descriptor; the prior CELV value is not a new completion.
        if ((analogInterrupt & 8) && analogBufferCount > 0) {
            analogBufferCount--;
            waitCompleted = true;
        }
        pb[0x116]=0xFF;
    }
    if (digitalInterrupt) pb[0x176]=0xFF;
'''+s[b:]
s=s.replace('pb[0x17B] = 0x1d; // PCM out - run, allow interrupts','pb[0x17B] = 0x1c; // S/PDIF explicitly not running in analogue-only mode')
a=s.index('\tpb[0x115] = pac97device->nextDescriptor;')
b=s.index('\n\t// increment to the next buffer descriptor',a)
s=s[:a]+'''    analogBufferCount++;
    __asm__ volatile("" ::: "memory");
    pb[0x115] = pac97device->nextDescriptor; // actual analogue LVI
'''+s[b:]
pathlib.Path(sys.argv[2]).write_text(s)
PY
