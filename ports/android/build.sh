#!/usr/bin/env bash
# Builds one APK with arm64-v8a and armeabi-v7a. See README.md.
set -euo pipefail

port=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$port/../.." && pwd)
build=$(realpath -m "${BUILD_DIR:-$root/build/android}")
jobs=${JOBS:-2}
: "${ANDROID_HOME:?Set ANDROID_HOME to the Android SDK}"
ndk=${ANDROID_NDK_HOME:-$ANDROID_HOME/ndk/28.2.13676358}
gradle=${GRADLE:-gradle}

for abi in arm64-v8a armeabi-v7a; do
    cmake -S "$root" -B "$build/$abi" -G Ninja \
        -DCMAKE_TOOLCHAIN_FILE="$ndk/build/cmake/android.toolchain.cmake" \
        -DANDROID_ABI="$abi" -DANDROID_PLATFORM=android-26 \
        -DANDROID_STL=c++_static -DCMAKE_BUILD_TYPE=Release "$@"
    cmake --build "$build/$abi" --target Lufia2Recomp --parallel "$jobs"
done

# Package stripped copies and keep the symbols in the build folders.
package=$build/package
rm -rf "$package"
strip=$(echo "$ndk"/toolchains/llvm/prebuilt/*/bin/llvm-strip)
sdl=$(sed -n 's/^SDL3_SOURCE_DIR:STATIC=//p' "$build/arm64-v8a/CMakeCache.txt")
for abi in arm64-v8a armeabi-v7a; do
    mkdir -p "$package/lib/$abi"
    "$strip" --strip-unneeded -o "$package/lib/$abi/libmain.so" "$build/$abi/libmain.so"
    "$strip" --strip-unneeded -o "$package/lib/$abi/libSDL3.so" \
        "$build/$abi/_deps/sdl3-build/libSDL3.so"
done
mkdir -p "$package/assets"
cp -r "$build/arm64-v8a/assets" "$package/assets/assets"
rm -rf "$package/assets/assets/shaders"

"$gradle" -p "$port" --no-daemon --max-workers="$jobs" --project-cache-dir "$build/gradle/cache" \
    -PnativeDir="$package" -PsdlDir="$sdl" -PoutputDir="$build/gradle" assembleRelease
cp "$build/gradle/app/outputs/apk/release/"*.apk "$build/"
ls -l "$build"/*.apk
