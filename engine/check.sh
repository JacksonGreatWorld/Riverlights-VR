#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
b="$PWD/.local/check"
mkdir -p "$b"
glslangValidator -l app/src/main/assets/scene.vert app/src/main/assets/scene.frag
for src in engine/tests/*Test.cpp; do
    exe="$b/$(basename "$src" .cpp)"
    clang++ -std=c++17 -O2 -Wall -Wextra -Werror -I engine/src -I engine/generated "$src" -o "$exe"
    "$exe" "$PWD/app/src/main/assets/valley.bin"
    echo "PASS $src"
done
