#!/bin/bash
set -eu
cd "$(dirname "$0")/../.."
out="$PWD/.local/lod/catalog"
RIVERLIGHTS_CATALOG=1 engine/preview/render.sh "$out"
for n in {1..20}; do
    ffmpeg -y -loglevel error -i "$out/zone$n.png" -vf scale=960:540 -q:v 3 -frames:v 1 "$out/zone$n.jpg"
done
cp "$out"/zone*.jpg app/src/main/res/drawable-nodpi/
