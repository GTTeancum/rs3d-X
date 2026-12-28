#!/bin/bash
# Gyro steering, rumble and the joystick page (t_pad.c) with pads of SDL's own making, against a finished build.
# usage: run.sh [BUILD...]     normally build-linux64 and build-linux. PAGE: joystick_P.slb of the game (tools/extract)
set -e
here=$(cd "$(dirname "$0")" && pwd); cd "$here/../.."
page=$(realpath -m "${PAGE:-../work/extracted/BUNDLE_002/files/SCOUNDREL/DATA/FETT/ROGUE/CONFIG/JOYSTICK_P.SLB}")
out=$(mktemp -d); trap 'rm -rf "$out"' EXIT
[ $# -gt 0 ] || set -- build-linux64 build-linux
for b in "$@"; do
    python3 - "$b" "$out" "$here/t_pad.c" <<'P'
import json, os, shlex, subprocess, sys
b, out, src = os.path.abspath(sys.argv[1]), sys.argv[2], sys.argv[3]
name = out + "/" + os.path.basename(b)
e = next(x for x in json.load(open(b + "/compile_commands.json")) if x["file"].endswith("src/sdl/input.c"))
c = shlex.split(e["command"]); c[c.index("-o") + 1] = name + ".o"; c[c.index("-c") + 1] = src
subprocess.run(c + ["-w"], cwd=b, check=True)
line = subprocess.run(["ninja", "-C", b, "-t", "commands", "rogue_squadron_re"], capture_output=True, text=True, check=True).stdout.strip().split("\n")[-1]
a = [x for x in shlex.split(line.replace(": && ", "", 1).rsplit(" && :", 1)[0]) if not x.endswith("src/linux/main.c.o") and "dependency-file" not in x]
a[a.index("-o") + 1] = name; a.insert(a.index("-o"), name + ".o")
subprocess.run(a, cwd=b, check=True)
P
    echo "== $b"; mkdir "$out/run-$(basename "$b")"
    (cd "$out/run-$(basename "$b")" && "$out/$(basename "$b")" "$page")      # its settings go to rogue_re.ini there
done
