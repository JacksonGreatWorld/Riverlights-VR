#!/bin/bash
# Source + baked data for the native Android target. Signing stays separate.
set -euo pipefail
cd "$(dirname "$0")"
sdk="${ANDROID_HOME:-$HOME/Library/Android/sdk}"
ndk="${ANDROID_NDK_HOME:-$sdk/ndk/28.2.13676358}"
bt="$sdk/build-tools/35.0.0"
bin="$ndk/toolchains/llvm/prebuilt/darwin-x86_64/bin"
glue="$ndk/sources/android/native_app_glue"
mkdir -p out
b="$(mktemp -d "$PWD/out/work.XXXXXXXX")"
trap 'rm -rf -- "$b"' EXIT
loader="$PWD/out/loader.aar"
if ! test -f "$loader"; then
  curl -fLSs --retry 2 https://repo.maven.apache.org/maven2/org/khronos/openxr/openxr_loader_for_android/1.1.49/openxr_loader_for_android-1.1.49.aar -o "$b/loader.aar"
  mv "$b/loader.aar" "$loader"
fi
echo "9a731db8a21bfc5c4be47c8862a508a2e4db3d7167062dc65683cedf7563f0cd  $loader" | shasum -a 256 -c -
unzip -oq "$loader" 'prefab/modules/headers/*' 'jni/arm64-v8a/*' 'META-INF/LICENSE' -d "$b"
cmp "$b/META-INF/LICENSE" assets/OpenXR-LICENSE
glslangValidator -l assets/scene.vert assets/scene.frag
for t in RiverlightRoute Trial Journey Traveller Hearth Opening Expedition; do
    clang++ -std=c++17 -Wall -Wextra -Werror -I native -I generated "tests/${t}Test.cpp" -o "$b/$t"
    "$b/$t" "$PWD/assets/valley.bin"
done
mkdir -p "$b/lib/arm64-v8a"
cp "$b/jni/arm64-v8a/libopenxr_loader.so" "$b/lib/arm64-v8a/"
"$bin/aarch64-linux-android30-clang" -fPIC -O2 -c "$glue/android_native_app_glue.c" -o "$b/glue.o"
"$bin/aarch64-linux-android30-clang++" -std=c++17 -O3 -fPIC -shared -static-libstdc++ -Wall -Wextra -Wno-missing-field-initializers \
  -I "$b/prefab/modules/headers/include" -I "$glue" -I native -I generated -Wl,-z,defs \
  native/main.cpp "$b/glue.o" -L"$b/lib/arm64-v8a" -lopenxr_loader -llog -landroid -lEGL -lGLESv3 -ljnigraphics -laaudio \
  -o "$b/lib/arm64-v8a/libriverlights.so"
"$bin/llvm-strip" --strip-unneeded "$b/lib/arm64-v8a/libriverlights.so"
"$bt/aapt2" compile --dir native/res -o "$b/resources.zip"
"$bt/aapt2" link --manifest native/AndroidManifest.xml -I "$sdk/platforms/android-35/android.jar" -o "$b/raw.apk" "$b/resources.zip"
(cd "$b"; zip -D -X -q -0 -r raw.apk lib -x "*/.*")
zip -D -X -q -6 -r -n .png:.jpg "$b/raw.apk" assets -x "*/.*"
"$bt/zipalign" -P 16 -f 4 "$b/raw.apk" out/Link-VR-unsigned.apk
"$bt/zipalign" -c -P 16 4 out/Link-VR-unsigned.apk
"$bt/aapt" dump badging out/Link-VR-unsigned.apk | grep -E '^application-label:|^package:|^native-code:|^launchable-activity:'
