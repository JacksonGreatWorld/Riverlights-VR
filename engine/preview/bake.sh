#!/bin/bash
set -eu
cd "$(dirname "$0")/../.."
mkdir -p .local/lod
clang++ -std=c++17 -O2 engine/preview/Boughs.cpp -o .local/lod/bake \
    -I/opt/homebrew/opt/libpng/include -I/opt/homebrew/opt/jpeg-turbo/include \
    -L/opt/homebrew/opt/libpng/lib -L/opt/homebrew/opt/jpeg-turbo/lib -lpng -lturbojpeg
cd app/src/main/assets
../../../../.local/lod/bake
