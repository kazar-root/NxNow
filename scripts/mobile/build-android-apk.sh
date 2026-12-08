#!/usr/bin/env bash
# Builds NxNow.apk for Android phones, tablets and Google TV / Android TV
# (Android 7.0+), without Gradle: CMake and the NDK for libmain.so, javac and
# d8 for SDL's activity, aapt2 for the manifest and icons, then zipalign and
# apksigner. One APK holds every ABI given; Android installs the right one.
#
#   scripts/mobile/build-android-apk.sh <build dir> <output.apk> <abi>=<deps prefix>...
#
# e.g. arm64-v8a=deps/arm64 armeabi-v7a=deps/armv7 (64-bit phones and tablets,
# and the 32-bit Android of many TVs).
#
# Environment:
#   ANDROID_HOME          SDK with build-tools;35.0.0 and platforms;android-35
#   ANDROID_NDK_HOME      NDK r28 or later
#   JAVA_HOME             JDK 17
#   LIBROMFS_GENERATOR    libromfs-generator built for this computer (optional)
#   NXNOW_ANDROID_KEYSTORE       release keystore (optional: a debug key otherwise)
#   NXNOW_ANDROID_KEYSTORE_PASS  file holding its password
#   NXNOW_ANDROID_KEY_ALIAS      key alias (default: nxnow)
#
# Each deps prefix comes from build-deps-android.sh for that ABI. The build
# dir must not contain spaces.
set -euo pipefail

BUILD=${1:?build directory}
OUTPUT=${2:?output APK}
shift 2
(($# > 0)) || { echo "give at least one <abi>=<deps prefix>" >&2; exit 2; }
# Two lists, same order (macOS's bash 3.2 has no associative arrays).
ABIS=()
DEPS_FOR=()
for pair in "$@"; do
    abi=${pair%%=*}
    case "$abi" in
        arm64-v8a | armeabi-v7a) ;;
        *) echo "unsupported ABI in $pair (arm64-v8a or armeabi-v7a)" >&2; exit 2 ;;
    esac
    ABIS+=("$abi")
    DEPS_FOR+=("${pair#*=}")
done
SDK=${ANDROID_HOME:?set ANDROID_HOME}
NDK=${ANDROID_NDK_HOME:?set ANDROID_NDK_HOME}
JAVA_HOME=${JAVA_HOME:?set JAVA_HOME to a JDK 17}
BUILD_TOOLS="$SDK/build-tools/35.0.0"
ANDROID_JAR="$SDK/platforms/android-35/android.jar"
MIN_SDK=24
TARGET_SDK=35
JOBS=$(sysctl -n hw.ncpu 2>/dev/null || nproc)
[[ "$BUILD" != *" "* ]] || { echo "build dir must not contain spaces: $BUILD" >&2; exit 2; }
for tool in "$BUILD_TOOLS/aapt2" "$BUILD_TOOLS/d8" "$BUILD_TOOLS/zipalign" "$BUILD_TOOLS/apksigner" "$ANDROID_JAR" \
    "$JAVA_HOME/bin/javac"; do
    [[ -e "$tool" ]] || { echo "missing: $tool" >&2; exit 2; }
done
for i in "${!ABIS[@]}"; do
    [[ -e "${DEPS_FOR[$i]}/lib/libSDL3.so" ]] || { echo "missing: ${DEPS_FOR[$i]}/lib/libSDL3.so" >&2; exit 2; }
done
export JAVA_HOME PATH="$JAVA_HOME/bin:$PATH"

ROOT=$(cd "$(dirname "$0")/../.." && pwd)
case "$(uname -s)" in
    Darwin) HOST_TAG=darwin-x86_64 ;;
    *) HOST_TAG=linux-x86_64 ;;
esac
STRIP="$NDK/toolchains/llvm/prebuilt/$HOST_TAG/bin/llvm-strip"
VERSION=$(sed -n 's/^set(NXNOW_VERSION "\([0-9.]*\)".*/\1/p' "$ROOT/CMakeLists.txt")
IFS=. read -r MAJOR MINOR PATCH <<<"$VERSION"
VERSION_CODE=$((MAJOR * 10000 + MINOR * 100 + ${PATCH:-0}))
mkdir -p "$BUILD"

for i in "${!ABIS[@]}"; do
    abi=${ABIS[$i]}
    echo "==> libmain.so (NxNow $VERSION, $abi)"
    CMAKE_ARGS=(
        -S "$ROOT" -B "$BUILD/app-$abi" -G Ninja
        -DCMAKE_BUILD_TYPE=Release
        -DNXNOW_VERSION="$VERSION"
        -DPLATFORM_ANDROID=ON
        -DCMAKE_TOOLCHAIN_FILE="$NDK/build/cmake/android.toolchain.cmake"
        -DANDROID_ABI="$abi"
        -DANDROID_PLATFORM="android-$MIN_SDK"
        -DNXNOW_MOBILE_DEPS="${DEPS_FOR[$i]}"
    )
    if [[ -n "${LIBROMFS_GENERATOR:-}" ]]; then
        CMAKE_ARGS+=(-DLIBROMFS_PREBUILT_GENERATOR="$LIBROMFS_GENERATOR")
    fi
    cmake "${CMAKE_ARGS[@]}" >"$BUILD/configure-$abi.log" 2>&1 || { tail -40 "$BUILD/configure-$abi.log"; exit 1; }
    cmake --build "$BUILD/app-$abi" --parallel "$JOBS" >"$BUILD/build-$abi.log" 2>&1 ||
        { grep -m 30 -E "error|undefined" "$BUILD/build-$abi.log"; exit 1; }
done

echo "==> classes.dex"
JAVA="$BUILD/java"
rm -rf "$JAVA" && mkdir -p "$JAVA/src" "$JAVA/classes" "$JAVA/dex"
# SDL's Java side, from the same SDL3 archive as libSDL3.so.
SDL_DIR=SDL-cca2894a6791954a1bbe5a5b502c6b6322535c58
tar -xf "$ROOT/third_party/mobile/SDL3-XITRIX-cca2894a.tar.gz" -C "$JAVA/src" "$SDL_DIR/android-project/app/src/main/java"
# Quoted: javac splits an argument file at spaces, and the source path may have some.
find "$JAVA/src/$SDL_DIR/android-project/app/src/main/java" "$ROOT/app/android/java" -name '*.java' |
    sed 's/.*/"&"/' >"$JAVA/sources.txt"
javac -encoding UTF-8 -source 8 -target 8 -bootclasspath "$ANDROID_JAR" -nowarn -Xlint:-options \
    -d "$JAVA/classes" @"$JAVA/sources.txt" >"$BUILD/javac.log" 2>&1 || { cat "$BUILD/javac.log"; exit 1; }
find "$JAVA/classes" -name '*.class' >"$JAVA/classes.txt"
"$BUILD_TOOLS/d8" --release --min-api "$MIN_SDK" --lib "$ANDROID_JAR" --output "$JAVA/dex" @"$JAVA/classes.txt"

echo "==> resources and manifest"
RES="$BUILD/res"
rm -rf "$RES" && mkdir -p "$RES"
sed -e "s/@NXNOW_VERSION@/$VERSION/" -e "s/@NXNOW_VERSION_CODE@/$VERSION_CODE/" \
    "$ROOT/app/android/AndroidManifest.xml.in" >"$RES/AndroidManifest.xml"
"$BUILD_TOOLS/aapt2" compile --dir "$ROOT/app/android/res" -o "$RES/compiled.zip"
"$BUILD_TOOLS/aapt2" link -I "$ANDROID_JAR" --manifest "$RES/AndroidManifest.xml" \
    --min-sdk-version "$MIN_SDK" --target-sdk-version "$TARGET_SDK" \
    -o "$BUILD/unaligned.apk" "$RES/compiled.zip"

echo "==> NxNow.apk"
STAGE="$BUILD/stage"
rm -rf "$STAGE" && mkdir -p "$STAGE"
cp "$JAVA/dex/classes.dex" "$STAGE/"
for i in "${!ABIS[@]}"; do
    abi=${ABIS[$i]}
    mkdir -p "$STAGE/lib/$abi"
    cp "$BUILD/app-$abi/libmain.so" "${DEPS_FOR[$i]}/lib/libSDL3.so" "$STAGE/lib/$abi/"
    "$STRIP" --strip-unneeded "$STAGE/lib/$abi/libmain.so" "$STAGE/lib/$abi/libSDL3.so"
done
(cd "$STAGE" && zip -q -r "$BUILD/unaligned.apk" classes.dex lib)
"$BUILD_TOOLS/zipalign" -p -f 4 "$BUILD/unaligned.apk" "$BUILD/aligned.apk"

KEYSTORE=${NXNOW_ANDROID_KEYSTORE:-}
ALIAS=${NXNOW_ANDROID_KEY_ALIAS:-nxnow}
if [[ -z "$KEYSTORE" ]]; then
    # A key for this computer only: Android refuses to update an app signed
    # with another key.
    KEYSTORE="$BUILD/debug.keystore"
    PASS_FILE="$BUILD/debug.pass"
    ALIAS=androiddebugkey
    echo android >"$PASS_FILE"
    [[ -f "$KEYSTORE" ]] || keytool -genkeypair -keystore "$KEYSTORE" -storepass android -keypass android \
        -alias "$ALIAS" -keyalg RSA -keysize 2048 -validity 10000 -dname "CN=Android Debug,O=Android,C=US" >/dev/null 2>&1
else
    PASS_FILE=${NXNOW_ANDROID_KEYSTORE_PASS:?set NXNOW_ANDROID_KEYSTORE_PASS to the file holding the keystore password}
fi
mkdir -p "$(dirname "$OUTPUT")"
# PKCS12 keystores: the key has the keystore's password, which apksigner tries
# first (a second --key-pass file: would read a second line from the same file).
"$BUILD_TOOLS/apksigner" sign --ks "$KEYSTORE" --ks-key-alias "$ALIAS" --ks-pass "file:$PASS_FILE" \
    --min-sdk-version "$MIN_SDK" --out "$OUTPUT" "$BUILD/aligned.apk"
"$BUILD_TOOLS/apksigner" verify --min-sdk-version "$MIN_SDK" "$OUTPUT"
rm -f "$OUTPUT.idsig"
echo "NxNow $VERSION for Android: $OUTPUT"
