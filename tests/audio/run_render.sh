#!/bin/bash
# Renders every effect and song and part of the speech with two builds, which have to agree within 2 (rounding in the songs) and must
# not be silent. Also the lock of the mixer (t_lock.c).
# usage: run_render.sh [BUILD1 BUILD2]     normally build-linux and build-linux64. SOUND: the folder with proj_SND (tools/extract)
set -e
here=$(cd "$(dirname "$0")" && pwd); cd "$here/../.."
sound=$(realpath "${SOUND:-../work/extracted/DATA_OUT/files/data/sound}"); out=$(mktemp -d); trap 'rm -rf "$out"' EXIT
[ $# = 2 ] || set -- build-linux build-linux64
build() { python3 - "$1" "$out" "$2" <<'P'
import json, os, shlex, subprocess, sys
b, out, src = os.path.abspath(sys.argv[1]), sys.argv[2], sys.argv[3]
name = out + "/" + os.path.basename(b)
e = next(x for x in json.load(open(b + "/compile_commands.json")) if x["file"].endswith("src/musyx/sal.c"))
c = shlex.split(e["command"]); c[c.index("-o") + 1] = name + ".o"; c[c.index("-c") + 1] = src
subprocess.run(c, cwd=b, check=True)
line = subprocess.run(["ninja", "-C", b, "-t", "commands", "rogue_squadron_re"], capture_output=True, text=True, check=True).stdout.strip().split("\n")[-1]
a = [x for x in shlex.split(line.replace(": && ", "", 1).rsplit(" && :", 1)[0]) if not x.endswith("src/linux/main.c.o") and "dependency-file" not in x]
a[a.index("-o") + 1] = name; a.insert(a.index("-o"), name + ".o")
subprocess.run(a, cwd=b, check=True)
P
}
for b in "$@"; do
    build "$b" "$here/t_lock.c"; "$out/$(basename "$b")"
    build "$b" "$here/t_render.c"
    n=$out/$(basename "$b"); mkdir "$n.out"; "$n" "$sound" "$n.out" | tail -1
done
python3 - "$out/$(basename "$1").out" "$out/$(basename "$2").out" <<'P'
import array, os, sys
bad = silent = 0
names = sorted(os.listdir(sys.argv[1]))
for n in names:
    x, y = (array.array("h", open(d + "/" + n, "rb").read()) for d in sys.argv[1:])
    if len(x) != len(y) or max(map(abs, map(int.__sub__, x, y)), default=0) > 2:
        bad += 1
        print("different:", n)
    if not n.startswith("song") and not any(x):     # some songs have no notes in their first 12 seconds
        silent += 1
        print("silent:", n)
print("%d sounds, %d different, %d silent" % (len(names), bad, silent))
sys.exit(bool(bad or silent))
P
