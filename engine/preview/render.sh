#!/bin/bash
# Reproduce the same camera and wind phase for engine comparisons on macOS.
set -euo pipefail
cd "$(dirname "$0")/../.."
out="${1:-$PWD/.local/greenery}"
mkdir -p "$out"
clang++ -DRIVERLIGHTS_PREVIEW -std=c++17 -O2 -Iengine/src -Iengine/generated -Iengine/preview \
    -I/opt/homebrew/opt/libpng/include -I/opt/homebrew/opt/jpeg-turbo/include \
    -L/opt/homebrew/opt/libpng/lib -L/opt/homebrew/opt/jpeg-turbo/lib \
    -framework OpenGL -lpng -lturbojpeg engine/preview/Greenery.cpp -o "$out/render"
"$out/render" "$PWD/app/src/main/assets" "$out"
