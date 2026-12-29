#!/bin/bash
# The setup screen's search for the game in a Steam folder (SteamCopy.java).
set -e
cd "$(dirname "$0")/../.."
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
src=tools/android/java/org/rs3d/game
javac -d "$out/classes" $src/Source.java $src/SteamCopy.java tests/android/SteamTest.java
java -cp "$out/classes" org.rs3d.game.SteamTest "$out/homes"
