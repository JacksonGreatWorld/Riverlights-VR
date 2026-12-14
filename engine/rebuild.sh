#!/bin/bash
# Optional native rebuild. The Android release build consumes the checked-in arm64 libraries.
set -euo pipefail
cd "$(dirname "$0")/.."
sdk="${ANDROID_HOME:-$HOME/Library/Android/sdk}"
ndk="${ANDROID_NDK_HOME:-$sdk/ndk/28.2.13676358}"
bin="$ndk/toolchains/llvm/prebuilt/$(uname -s | tr '[:upper:]' '[:lower:]')-x86_64/bin"
glue="$ndk/sources/android/native_app_glue"
b="$PWD/.local/native"
out=app/src/main/jniLibs/arm64-v8a
mkdir -p "$b" "$out"
loader="$b/loader.aar"
if ! test -f "$loader"; then
  curl -fLSs --retry 2 https://repo.maven.apache.org/maven2/org/khronos/openxr/openxr_loader_for_android/1.1.49/openxr_loader_for_android-1.1.49.aar -o "$loader"
fi
echo "9a731db8a21bfc5c4be47c8862a508a2e4db3d7167062dc65683cedf7563f0cd  $loader" | shasum -a 256 -c -
unzip -oq "$loader" 'prefab/modules/headers/*' 'jni/arm64-v8a/*' 'META-INF/LICENSE' -d "$b"
cmp "$b/META-INF/LICENSE" app/src/main/assets/OpenXR-LICENSE
"$bin/aarch64-linux-android35-clang" -fPIC -O2 -c "$glue/android_native_app_glue.c" -o "$b/glue.o"
"$bin/aarch64-linux-android35-clang++" -std=c++17 -O3 -fPIC -shared -static-libstdc++ -Wall -Wextra -Wno-missing-field-initializers \
    -I "$b/prefab/modules/headers/include" -I "$glue" -I engine/src -I engine/generated -Wl,-z,defs \
    engine/src/main.cpp "$b/glue.o" -L"$b/jni/arm64-v8a" -lopenxr_loader -llog -landroid -lEGL -lGLESv3 -ljnigraphics -laaudio \
    -o "$b/libriverlights.so"
"$bin/llvm-strip" --strip-unneeded "$b/libriverlights.so"
cp "$b/libriverlights.so" "$b/jni/arm64-v8a/libopenxr_loader.so" "$out/"
shasum -a 256 "$out/"*.so
