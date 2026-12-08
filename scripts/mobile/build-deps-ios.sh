#!/usr/bin/env bash
# Builds NxNow's C libraries for iPhone and iPad as static libraries.
#
#   scripts/mobile/build-deps-ios.sh <iphonesimulator|iphoneos> <work dir> <prefix>
#
# The work dir and the prefix must not contain spaces (FFmpeg's configure
# does not support them). Sources come from third_party/mobile (FFmpeg, curl,
# opus, jansson, SDL3) and from extern/libpeer/third_party (mbedtls, libsrtp,
# usrsctp, cJSON), the same copies as the Switch builds.
set -euo pipefail

SDK_NAME=${1:?iphonesimulator or iphoneos}
WORK=${2:?work directory}
PREFIX=${3:?install prefix}
MIN_IOS=15.0
JOBS=$(sysctl -n hw.ncpu)

case "$SDK_NAME" in
    iphonesimulator) TARGET="arm64-apple-ios${MIN_IOS}-simulator" ;;
    iphoneos) TARGET="arm64-apple-ios${MIN_IOS}" ;;
    *) echo "unknown SDK $SDK_NAME" >&2; exit 2 ;;
esac
for path in "$WORK" "$PREFIX"; do
    if [[ "$path" == *" "* ]]; then
        echo "path must not contain spaces: $path" >&2
        exit 2
    fi
done

ROOT=$(cd "$(dirname "$0")/../.." && pwd)
VENDOR="$ROOT/third_party/mobile"
PEER_DEPS="$ROOT/extern/libpeer/third_party"
SDK=$(xcrun --sdk "$SDK_NAME" --show-sdk-path)
CC=$(xcrun --sdk "$SDK_NAME" -f clang)
CXX=$(xcrun --sdk "$SDK_NAME" -f clang++)
CFLAGS="-target $TARGET -isysroot $SDK -O2 -fPIC -ffunction-sections -fdata-sections"
SRC="$WORK/src"
BUILD="$WORK/build-$SDK_NAME"
mkdir -p "$SRC" "$BUILD" "$PREFIX"

CMAKE_COMMON=(
    -G Ninja
    -DCMAKE_BUILD_TYPE=Release
    -DCMAKE_SYSTEM_NAME=iOS
    -DCMAKE_OSX_SYSROOT="$SDK_NAME"
    -DCMAKE_OSX_ARCHITECTURES=arm64
    -DCMAKE_OSX_DEPLOYMENT_TARGET="$MIN_IOS"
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
    sed -i '' -e '/^#define MBEDTLS_NO_PLATFORM_ENTROPY$/d' -e '/^#define MBEDTLS_TEST_NULL_ENTROPY$/d' \
        -e 's|^#define MBEDTLS_SSL_SESSION_TICKETS$|//#define MBEDTLS_SSL_SESSION_TICKETS|' "$config"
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
    sed -i '' -e '/^#define __SWITCH__ 1$/d' "$SRC/usrsctp/usrsctplib/user_socketvar.h" \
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
    -DCURL_USE_MBEDTLS=ON -DCURL_USE_OPENSSL=OFF -DHAVE_PIPE2=OFF -DHAVE_ACCEPT4=OFF \
    -DMBEDTLS_INCLUDE_DIR="$PREFIX/include" \
    -DMBEDTLS_LIBRARY="$PREFIX/lib/libmbedtls.a" \
    -DMBEDX509_LIBRARY="$PREFIX/lib/libmbedx509.a" \
    -DMBEDCRYPTO_LIBRARY="$PREFIX/lib/libmbedcrypto.a" \
    -DCURL_ZLIB=ON -DCURL_BROTLI=OFF -DCURL_ZSTD=OFF -DUSE_NGHTTP2=OFF -DUSE_LIBIDN2=OFF \
    -DCURL_USE_LIBPSL=OFF -DCURL_USE_LIBSSH2=OFF -DCURL_USE_LIBSSH=OFF -DUSE_APPLE_IDN=OFF \
    -DHTTP_ONLY=ON -DCURL_DISABLE_LDAP=ON -DCURL_DISABLE_WEBSOCKETS=OFF \
    -DBUILD_CURL_EXE=OFF -DBUILD_LIBCURL_DOCS=OFF -DBUILD_MISC_DOCS=OFF -DENABLE_CURL_MANUAL=OFF \
    -DBUILD_TESTING=OFF -DBUILD_EXAMPLES=OFF -DCURL_CA_BUNDLE=none -DCURL_CA_PATH=none

# FFmpeg: H.264, HEVC and AV1 decoders only, through VideoToolbox (and H.264
# and HEVC in software).
# FFmpeg 8: the first release whose VideoToolbox path decodes AV1.
extract ffmpeg-8.0.4.tar.xz ffmpeg-8.0.4
if ! stamp ffmpeg; then
    echo "==> ffmpeg"
    rm -rf "$BUILD/ffmpeg"
    mkdir -p "$BUILD/ffmpeg"
    (
        cd "$BUILD/ffmpeg"
        "$SRC/ffmpeg-8.0.4/configure" \
            --prefix="$PREFIX" --enable-cross-compile --target-os=darwin --arch=aarch64 \
            --cc="$CC" --cxx="$CXX" --sysroot="$SDK" \
            --extra-cflags="-target $TARGET -fPIC" --extra-ldflags="-target $TARGET" \
            --enable-static --disable-shared --enable-pic \
            --disable-programs --disable-doc --disable-debug --disable-everything \
            --disable-avformat --disable-avdevice --disable-avfilter --disable-swscale \
            --enable-swresample \
            --enable-decoder=h264,hevc,av1 --enable-parser=h264,hevc,av1 \
            --enable-videotoolbox --enable-hwaccel=h264_videotoolbox,hevc_videotoolbox,av1_videotoolbox \
            --disable-network --disable-iconv --disable-zlib --disable-bzlib --disable-lzma \
            --disable-securetransport --disable-audiotoolbox --disable-appkit --disable-avfoundation \
            --disable-coreimage --disable-metal --disable-sdl2 --disable-xlib --disable-libxcb
    ) >"$BUILD/ffmpeg.log" 2>&1 || { tail -40 "$BUILD/ffmpeg.log"; exit 1; }
    make -C "$BUILD/ffmpeg" -j"$JOBS" install >>"$BUILD/ffmpeg.log" 2>&1 ||
        { tail -40 "$BUILD/ffmpeg.log"; exit 1; }
    rm -rf "$BUILD/ffmpeg"
    done_stamp ffmpeg
fi

# SDL3: XITRIX's fork at the commit the Switch 2 build uses (Borealis's window and input).
extract SDL3-XITRIX-cca2894a.tar.gz SDL-cca2894a6791954a1bbe5a5b502c6b6322535c58
cmake_build sdl3 "$SRC/SDL-cca2894a6791954a1bbe5a5b502c6b6322535c58" \
    -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST_LIBRARY=OFF -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF \
    -DSDL_VULKAN=OFF -DSDL_GPU=OFF -DSDL_RENDER_GPU=OFF -DSDL_RENDER_METAL=OFF

echo "NxNow iOS libraries ($SDK_NAME) installed in $PREFIX"
