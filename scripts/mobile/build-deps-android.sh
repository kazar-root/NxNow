#!/usr/bin/env bash
# Builds NxNow's C libraries for Android (Android 7.0 and later), for one ABI:
# arm64-v8a (phones and tablets, the default) or armeabi-v7a (the 32-bit
# Android of many Google TV and Android TV devices).
#
#   ANDROID_NDK_HOME=<ndk> [ANDROID_ABI=armeabi-v7a] \
#       scripts/mobile/build-deps-android.sh <work dir> <prefix>
#
# Static libraries, except SDL3: SDLActivity loads libSDL3.so beside
# libmain.so, and Borealis's Android platform has its own JNI_OnLoad.
# The work dir and the prefix must not contain spaces (FFmpeg's configure
# does not support them). Sources: third_party/mobile and
# extern/libpeer/third_party, as for iOS.
set -euo pipefail

WORK=${1:?work directory}
PREFIX=${2:?install prefix}
NDK=${ANDROID_NDK_HOME:?set ANDROID_NDK_HOME to the Android NDK}
API=24
ABI=${ANDROID_ABI:-arm64-v8a}
case "$ABI" in
    arm64-v8a) TRIPLE=aarch64-linux-android; FFMPEG_ARCH=(--arch=aarch64) ;;
    armeabi-v7a) TRIPLE=armv7a-linux-androideabi; FFMPEG_ARCH=(--arch=arm --cpu=armv7-a --enable-neon) ;;
    *) echo "unsupported ANDROID_ABI: $ABI (arm64-v8a or armeabi-v7a)" >&2; exit 2 ;;
esac
JOBS=$(sysctl -n hw.ncpu 2>/dev/null || nproc)

for path in "$WORK" "$PREFIX"; do
    if [[ "$path" == *" "* ]]; then
        echo "path must not contain spaces: $path" >&2
        exit 2
    fi
done

ROOT=$(cd "$(dirname "$0")/../.." && pwd)
VENDOR="$ROOT/third_party/mobile"
PEER_DEPS="$ROOT/extern/libpeer/third_party"
case "$(uname -s)" in
    Darwin) HOST_TAG=darwin-x86_64; SED_INPLACE=(sed -i '') ;;
    *) HOST_TAG=linux-x86_64; SED_INPLACE=(sed -i) ;;
esac
TOOLCHAIN="$NDK/toolchains/llvm/prebuilt/$HOST_TAG"
CC="$TOOLCHAIN/bin/$TRIPLE$API-clang"
CXX="$TOOLCHAIN/bin/$TRIPLE$API-clang++"
[[ -x "$CC" ]] || { echo "NDK compiler not found: $CC" >&2; exit 2; }
SRC="$WORK/src"
BUILD="$WORK/build-android-$ABI"
mkdir -p "$SRC" "$BUILD" "$PREFIX"

CMAKE_COMMON=(
    -G Ninja
    -DCMAKE_BUILD_TYPE=Release
    -DCMAKE_TOOLCHAIN_FILE="$NDK/build/cmake/android.toolchain.cmake"
    -DANDROID_ABI="$ABI"
    -DANDROID_PLATFORM="android-$API"
    -DCMAKE_INSTALL_PREFIX="$PREFIX"
    -DCMAKE_PREFIX_PATH="$PREFIX"
    -DCMAKE_FIND_ROOT_PATH="$PREFIX"
    -DCMAKE_POSITION_INDEPENDENT_CODE=ON
    -DCMAKE_POLICY_VERSION_MINIMUM=3.5
    -DBUILD_SHARED_LIBS=OFF
    -DCMAKE_C_FLAGS="-ffunction-sections -fdata-sections"
    -DCMAKE_CXX_FLAGS="-ffunction-sections -fdata-sections"
)

stamp() { [[ -f "$PREFIX/.built-$1" ]]; }
done_stamp() { touch "$PREFIX/.built-$1"; }

cmake_build() { # name source [cmake args...]
    local name=$1 source=$2
    shift 2
    if stamp "$name"; then return; fi
    echo "==> $name"
    rm -rf "$BUILD/$name"
    cmake -S "$source" -B "$BUILD/$name" "${CMAKE_COMMON[@]}" "$@" >"$BUILD/$name.log" 2>&1 ||
        { tail -40 "$BUILD/$name.log"; exit 1; }
    cmake --build "$BUILD/$name" --parallel "$JOBS" >>"$BUILD/$name.log" 2>&1 ||
        { tail -40 "$BUILD/$name.log"; exit 1; }
    cmake --install "$BUILD/$name" >>"$BUILD/$name.log" 2>&1 ||
        { tail -40 "$BUILD/$name.log"; exit 1; }
    rm -rf "$BUILD/$name"
    done_stamp "$name"
}

extract() { # archive directory-name
    if [[ ! -d "$SRC/$2" ]]; then
        echo "==> extract $2"
        tar -xf "$VENDOR/$1" -C "$SRC"
    fi
}

# mbedtls: the Switch build turns off the platform entropy source.
# Phones have one (/dev/urandom), so this copy keeps it.
if ! stamp mbedtls; then
    rm -rf "$SRC/mbedtls"
    rsync -a --exclude tests --exclude docs --exclude programs "$PEER_DEPS/mbedtls/" "$SRC/mbedtls/"
    mkdir -p "$SRC/mbedtls/programs" "$SRC/mbedtls/tests"
    : >"$SRC/mbedtls/programs/CMakeLists.txt"
    : >"$SRC/mbedtls/tests/CMakeLists.txt"
    config="$SRC/mbedtls/include/mbedtls/mbedtls_config.h"
    # Session tickets off: curl 8.16 enables them through an mbedtls 3.6 call.
    # AESCE off: the NDK's clang rejects its ARMv8 crypto intrinsics without +crypto.
    "${SED_INPLACE[@]}" -e '/^#define MBEDTLS_NO_PLATFORM_ENTROPY$/d' -e '/^#define MBEDTLS_TEST_NULL_ENTROPY$/d' \
        -e 's|^#define MBEDTLS_SSL_SESSION_TICKETS$|//#define MBEDTLS_SSL_SESSION_TICKETS|' \
        -e 's|^#define MBEDTLS_AESCE_C$|//#define MBEDTLS_AESCE_C|' "$config"
    grep -q '^#define MBEDTLS_SSL_DTLS_SRTP' "$config" || { echo "DTLS-SRTP missing from mbedtls config" >&2; exit 1; }
fi
cmake_build mbedtls "$SRC/mbedtls" -DENABLE_TESTING=OFF -DENABLE_PROGRAMS=OFF -DGEN_FILES=ON \
    -DMBEDTLS_FATAL_WARNINGS=OFF

cmake_build cjson "$PEER_DEPS/cJSON" -DENABLE_CJSON_TEST=OFF -DENABLE_CJSON_UTILS=OFF \
    -DBUILD_SHARED_AND_STATIC_LIBS=OFF
cmake_build srtp2 "$PEER_DEPS/libsrtp" -DLIBSRTP_TEST_APPS=OFF -DTEST_APPS=OFF
# usrsctp: the vendored copy forces __SWITCH__ in two headers for the console.
if ! stamp usrsctp; then
    rm -rf "$SRC/usrsctp"
    rsync -a --exclude programs --exclude fuzzer "$PEER_DEPS/usrsctp/" "$SRC/usrsctp/"
    "${SED_INPLACE[@]}" -e '/^#define __SWITCH__ 1$/d' "$SRC/usrsctp/usrsctplib/user_socketvar.h" \
        "$SRC/usrsctp/usrsctplib/user_malloc.h"
    if grep -rq '^#define __SWITCH__' "$SRC/usrsctp/usrsctplib"; then
        echo "usrsctp still defines __SWITCH__" >&2
        exit 1
    fi
fi
cmake_build usrsctp "$SRC/usrsctp" -Dsctp_build_programs=OFF -Dsctp_build_fuzzer=OFF \
    -Dsctp_inet6=0 -Dsctp_werror=0

extract opus-1.6.1.tar.gz opus-1.6.1
cmake_build opus "$SRC/opus-1.6.1" -DOPUS_BUILD_PROGRAMS=OFF -DOPUS_BUILD_TESTING=OFF \
    -DOPUS_INSTALL_PKG_CONFIG_MODULE=ON -DOPUS_INSTALL_CMAKE_CONFIG_MODULE=OFF

extract jansson-2.14.tar.gz jansson-2.14
cmake_build jansson "$SRC/jansson-2.14" -DJANSSON_BUILD_DOCS=OFF -DJANSSON_EXAMPLES=OFF \
    -DJANSSON_WITHOUT_TESTS=ON -DJANSSON_BUILD_SHARED_LIBS=OFF

extract curl-8.16.0.tar.xz curl-8.16.0
cmake_build curl "$SRC/curl-8.16.0" \
    -DCURL_USE_MBEDTLS=ON -DCURL_USE_OPENSSL=OFF \
    -DMBEDTLS_INCLUDE_DIR="$PREFIX/include" \
    -DMBEDTLS_LIBRARY="$PREFIX/lib/libmbedtls.a" \
    -DMBEDX509_LIBRARY="$PREFIX/lib/libmbedx509.a" \
    -DMBEDCRYPTO_LIBRARY="$PREFIX/lib/libmbedcrypto.a" \
    -DCURL_ZLIB=ON -DCURL_BROTLI=OFF -DCURL_ZSTD=OFF -DUSE_NGHTTP2=OFF -DUSE_LIBIDN2=OFF \
    -DCURL_USE_LIBPSL=OFF -DCURL_USE_LIBSSH2=OFF -DCURL_USE_LIBSSH=OFF \
    -DHTTP_ONLY=ON -DCURL_DISABLE_LDAP=ON -DCURL_DISABLE_WEBSOCKETS=OFF \
    -DBUILD_CURL_EXE=OFF -DBUILD_LIBCURL_DOCS=OFF -DBUILD_MISC_DOCS=OFF -DENABLE_CURL_MANUAL=OFF \
    -DBUILD_TESTING=OFF -DBUILD_EXAMPLES=OFF -DCURL_CA_BUNDLE=none -DCURL_CA_PATH=none

# FFmpeg: H.264 and HEVC decoders, in software as on iPhone and iPad.
extract ffmpeg-7.1.2.tar.xz ffmpeg-7.1.2
if ! stamp ffmpeg; then
    echo "==> ffmpeg"
    rm -rf "$BUILD/ffmpeg"
    mkdir -p "$BUILD/ffmpeg"
    # The NDK's tools by name only: FFmpeg keeps its configure line in the
    # library (av_configuration), and the NDK's path holds the user's name.
    (
        cd "$BUILD/ffmpeg"
        export PATH="$TOOLCHAIN/bin:$PATH"
        "$SRC/ffmpeg-7.1.2/configure" \
            --prefix="$PREFIX" --enable-cross-compile --target-os=android "${FFMPEG_ARCH[@]}" \
            --cc="$TRIPLE$API-clang" --cxx="$TRIPLE$API-clang++" \
            --ar=llvm-ar --nm=llvm-nm --ranlib=llvm-ranlib --strip=llvm-strip \
            --extra-cflags="-fPIC" \
            --enable-static --disable-shared --enable-pic \
            --disable-programs --disable-doc --disable-debug --disable-everything \
            --disable-avformat --disable-avdevice --disable-avfilter --disable-swscale --disable-postproc \
            --enable-swresample \
            --enable-decoder=h264,hevc --enable-parser=h264,hevc \
            --disable-jni --disable-mediacodec --disable-vulkan \
            --disable-network --disable-iconv --disable-zlib --disable-bzlib --disable-lzma \
            --disable-sdl2 --disable-xlib --disable-libxcb
    ) >"$BUILD/ffmpeg.log" 2>&1 || { tail -40 "$BUILD/ffmpeg.log"; exit 1; }
    PATH="$TOOLCHAIN/bin:$PATH" make -C "$BUILD/ffmpeg" -j"$JOBS" install >>"$BUILD/ffmpeg.log" 2>&1 ||
        { tail -40 "$BUILD/ffmpeg.log"; exit 1; }
    rm -rf "$BUILD/ffmpeg"
    done_stamp ffmpeg
fi

# SDL3: XITRIX's fork at the commit the Switch 2 and iOS builds use, as
# libSDL3.so (SDLActivity loads it).
extract SDL3-XITRIX-cca2894a.tar.gz SDL-cca2894a6791954a1bbe5a5b502c6b6322535c58
cmake_build sdl3 "$SRC/SDL-cca2894a6791954a1bbe5a5b502c6b6322535c58" \
    -DBUILD_SHARED_LIBS=ON -DSDL_SHARED=ON -DSDL_STATIC=OFF -DSDL_TEST_LIBRARY=OFF -DSDL_TESTS=OFF \
    -DSDL_EXAMPLES=OFF -DSDL_VULKAN=OFF -DSDL_GPU=OFF -DSDL_RENDER_GPU=OFF

echo "NxNow Android libraries ($ABI) installed in $PREFIX"
