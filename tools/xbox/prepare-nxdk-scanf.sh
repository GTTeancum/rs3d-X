#!/usr/bin/env bash
# Build a private fixed copy of the pinned SDK's public-domain scanner.
# Never modify the selected SDK checkout or substitute any game data.
set -euo pipefail
: "${NXDK_DIR:?Select the pinned NXDK checkout}"
dst=${1:?usage: prepare-nxdk-scanf.sh OUTPUT_C}
python3 - "$NXDK_DIR/lib/pdclib/functions/_PDCLIB/_PDCLIB_scan.c" "$dst" <<'PY'
from pathlib import Path
import sys
s=Path(sys.argv[1]).read_text()
a=s.index("        case 's':\n")
b=s.index("        case '[':",a)
old=s[a:b]
assert "/* matching error */" in old and "char * c = va_arg( status->arg, char * );" in old
new=old.replace("char * c = va_arg( status->arg, char * );",
                "char * c = (status->flags & E_suppressed) ? NULL : va_arg( status->arg, char * );",1)
new=new.replace("""                    UNGET( rc, status );
                    if ( value_parsed )""","""                    if ( value_parsed )""",1)
new=new.replace("""                        /* matching sequence terminated by whitespace */
                        *c = '\\0';
                        ++status->n;""","""                        /* matching sequence terminated by whitespace */
                        UNGET( rc, status );
                        if ( c ) { *c = '\\0'; ++status->n; }""",1)
new=new.replace("""                        /* matching error */
                        return NULL;""","""                        /* ISO scanf skips leading whitespace for %s;
                         * these consumed bytes do not count against width. */
                        --status->current;
                        continue;""",1)
new=new.replace("""                    *(c++) = rc;""","""                    if ( c ) *(c++) = rc;""",1)
new=new.replace("""                *c = '\\0';
                ++status->n;""","""                if ( c ) { *c = '\\0'; ++status->n; }""",1)
assert new!=old and new.count("--status->current;")==1 and new.count("if ( c )")==3
Path(sys.argv[2]).write_text(s[:a]+new+s[b:])
PY
