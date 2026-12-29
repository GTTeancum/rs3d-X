#!/bin/bash
# VR without a headset (README.md), against a finished 64-bit Linux build.
# usage: run.sh [BUILD]     normally build-linux64. GAME: a folder with the game's data; without it only the numbers are tested
set -e
here=$(cd "$(dirname "$0")" && pwd); cd "$here/../.."
b=$(realpath "${1:-build-linux64}"); game=$(realpath -m "${GAME:-../work/game}")
out=$(mktemp -d); trap 'rm -rf "$out"' EXIT
python3 - "$b" "$out" "$here/t_eyes.c" <<'P'
import json, shlex, subprocess, sys
b, out, src = sys.argv[1:4]
e = next(x for x in json.load(open(b + "/compile_commands.json")) if x["file"].endswith("src/vr/vr.c"))
c = shlex.split(e["command"]); c[c.index("-o") + 1] = out + "/t.o"; c[c.index("-c") + 1] = src
subprocess.run(c + ["-w"], cwd=b, check=True)
line = subprocess.run(["ninja", "-C", b, "-t", "commands", "rogue_squadron_re"], capture_output=True, text=True, check=True).stdout.strip().split("\n")[-1]
a = [x for x in shlex.split(line.replace(": && ", "", 1).rsplit(" && :", 1)[0])
     if not x.endswith(("src/linux/main.c.o", "src/vr/vr.c.o")) and "dependency-file" not in x]
a[a.index("-o") + 1] = out + "/t_eyes"; a.insert(a.index("-o"), out + "/t.o")
subprocess.run(a, cwd=b, check=True)
P
"$out/t_eyes"
[ -d "$game" ] || { echo "no game in $game: the rest is left out"; exit 0; }

gcc -shared -fPIC -O1 -Wall -Ithird_party -Ithird_party/bgfx/3rdparty/khronos tests/vr/runtime.c -o "$out/runtime.so" -ldl -lm
echo '{"file_format_version": "1.0.0", "runtime": {"library_path": "./runtime.so"}}' > "$out/runtime.json"
export XR_RUNTIME_JSON=$out/runtime.json RE_VR=1 SDL_VIDEO_DRIVER=offscreen SDL_AUDIO_DRIVER=dummy RE_WINDOWED=1
bad=0
one() {     # NAME LEVEL SECONDS HEAD LEAST-SCENES
    d=$out/$1; mkdir "$d"
    for f in "$game"/*; do
        case ${f##*/} in
        PlayerProfiles) cp -r "$f" "$d/" ;;
        *.ini) cp "$f" "$d/" ;;
        *.LOG|*.log|*.exe|*.EXE|*.dll|*.DLL) ;;
        *) ln -s "$(realpath "$f")" "$d/" ;;
        esac
    done
    [ -f "$d/rogue_re.ini" ] && sed -i -E "s/^(Antialiasing|Reflections) = .*/\1 = 4 00 00 00 00/; s/^Lighting = .*/Lighting = 4 0${6:-0} 00 00 00/" "$d/rogue_re.ini"
    [ "$2" = 0 ] || export RE_LEVEL=$2
    code=0; (cd "$d" && RE_FAST=$3 FAKE_HEAD=$4 FAKE_LOG=$d/shown timeout -k 3 180 "$b/rogue_squadron_re" > out.txt 2>&1) || code=$?
    unset RE_LEVEL
    frames=0 scenes=0 screens=0
    [ ! -f "$d/shown" ] || read -r _ frames _ scenes _ screens _ < "$d/shown"
    if [ $code = 0 ] && grep -aqs 'fast: the end' "$d/rogue_re.log" && [ "$scenes" -ge "$5" ] && [ "$screens" -ge 1 ]; then
        echo "ok   $1: $frames frames, $scenes of the scene, $screens of the screen"
    else
        echo "BAD  $1 (exit $code): $(cat "$d/shown" 2>/dev/null)"; grep -a 'FAKE XR\|vr:' "$d/out.txt" "$d/rogue_re.log" | tail -5; bad=1
    fi
}
one menus 0 20 "150 0 0 0.3 1.2 -0.5" 0
# The laser pointer: it makes a pilot, typing "Ja-q", in the folder of "menus". In real time: with RE_FAST the clock all but
# stands still in the menus. The opening plays first, almost a minute.
aim="-1.306 1.104 -2.5, 0.293 -0.809 -2.2, -0.879 -0.809 -2.2, 0.684 -0.981 -2.2, -0.879 -0.637 -2.2, 0.781 -1.153 -2.2"
code=0; (cd "$out/menus" && FAKE_HEAD="0 0 0 0 0 0" FAKE_AIM=$aim timeout -k 3 130 "$b/rogue_squadron_re" > out.txt 2>&1) || code=$?
if [ $code = 124 ] && grep -aqs 'Ja-q' "$out"/menus/PlayerProfiles/*.sav; then echo "ok   laser pointer and keyboard"; else echo "BAD  laser pointer and keyboard (exit $code)"; grep -a 'FAKE XR' "$out/menus/out.txt"; bad=1; fi
RE_LEVEL_SELECT=1 one mission-select 0 25 turn 300          # needs a pilot in the game's folder
FAKE_PACE=1 one opening 0 22 turn 300
RE_LEVEL_INTRO=1 one cutscene 13 40 turn 1000
one mission-1-ahead 1 25 "-100 0 0 1 1.5 2" 100
one mission-1-turning 1 60 turn 1000
FAKE_PAD="0.3 -0.2 1 0" one mission-3-controllers 3 40 "0 0 0 0 0 0" 100
grep -aqs 'vr: the controllers are there' "$out/mission-3-controllers/rogue_re.log" || { echo "BAD  no pad from the controllers"; bad=1; }
grep -a 'controls of\|has no' "$out/mission-3-controllers/rogue_re.log"
one mission-7-turning 7 60 turn 1000 5
one mission-16-turning 16 60 turn 1000 5
exit $bad
