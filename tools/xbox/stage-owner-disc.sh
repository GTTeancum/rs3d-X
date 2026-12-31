#!/usr/bin/env bash
# Private owner-data staging for the tested GOG 1.2 installation layout.
# No data downloads, archive decoding, or release upload.
set -euo pipefail
xbe=${1:?usage: stage-owner-disc.sh PRIVATE_XBE OWNER_GAME_FOLDER NEW_OUTPUT_DIRECTORY}
game=${2:?missing installed game folder}
out=${3:?missing fresh output directory}
: "${NXDK_DIR:?Set NXDK_DIR to the pinned NXDK checkout}"
xbe=$(realpath "$xbe")
game=$(realpath "$game")
[[ -f "$xbe" && -d "$game" ]] || { echo "Missing XBE or installation" >&2; exit 1; }
[[ "$(head -c 4 "$xbe")" == XBEH ]] || { echo "Not an XBE" >&2; exit 1; }
iso_tool="$NXDK_DIR/tools/extract-xiso/build/extract-xiso"
[[ -x "$iso_tool" ]] || { echo "Build the pinned NXDK extract-xiso first" >&2; exit 1; }
[[ ! -e "$out" ]] || { echo "Use a new output directory" >&2; exit 1; }

# Known-good GOG files required by the original data paths. They remain
# opaque files from the owner's installation; no content is extracted.
files=(BUNDLE.000 BUNDLE.001 BUNDLE.002 BUNDLE.003
    DATA/BUNDLE.000 DATA/BUNDLE.001 DATA/OUT/DATA.HDR DATA/OUT/DATA.DAT)
sizes=(12976445 96834 525546 6149 76170 20615983 96 31670192)
for i in "${!files[@]}"; do
    f="${files[i]}"
    [[ -f "$game/$f" ]] || { echo "Missing owner file: $f" >&2; exit 1; }
    [[ "$(wc -c < "$game/$f")" == "${sizes[i]}" ]] ||
        { echo "Unsupported owner file size: $f" >&2; exit 1; }
done
mkdir -p "$out/disc"
out=$(cd "$out" && pwd)
cp -p "$xbe" "$out/disc/default.xbe"
for f in "${files[@]}"; do
    mkdir -p "$out/disc/$(dirname "$f")"
    cp -p "$game/$f" "$out/disc/$f"
    cmp -s "$game/$f" "$out/disc/$f" || { echo "Copy mismatch: $f" >&2; exit 1; }
done
cmp -s "$xbe" "$out/disc/default.xbe" || exit 1
"$iso_tool" -c "$out/disc" "$out/rogue-squadron-private.iso"
echo "Private owner-data XISO staged. Do not redistribute, commit, or upload it."
