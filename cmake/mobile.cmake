# iPhone, iPad and Android build of NxNow (see cmake/mobile-toolchain.cmake).
# Same application code as the Switch; the platform differences are:
# - Borealis on SDL3 and OpenGL ES 3, video drawn by GLVideoRenderer;
# - audio and microphone through SDL3 and libopus;
# - resources embedded with libromfs, data in the app's private folder.

if (PLATFORM_IOS)
    enable_language(OBJC OBJCXX)
endif ()

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(NXNOW_DEPS "${NXNOW_MOBILE_DEPS}")

# SDL3, prebuilt (XITRIX's fork, the commit the Switch 2 build uses).
set(SDL3_DIR "${NXNOW_DEPS}/lib/cmake/SDL3")
find_package(SDL3 REQUIRED CONFIG)

# Resources: the Switch RomFS contents NxNow uses, embedded in the binary.
set(NXNOW_ROMFS "${CMAKE_BINARY_DIR}/romfs")
file(REMOVE_RECURSE "${NXNOW_ROMFS}")
file(COPY
        "${CMAKE_SOURCE_DIR}/resources/certs"
        "${CMAKE_SOURCE_DIR}/resources/font"
        "${CMAKE_SOURCE_DIR}/resources/i18n"
        "${CMAKE_SOURCE_DIR}/resources/img"
        "${CMAKE_SOURCE_DIR}/resources/material"
        "${CMAKE_SOURCE_DIR}/resources/credits.txt"
    DESTINATION "${NXNOW_ROMFS}"
    PATTERN "README.md" EXCLUDE
    PATTERN ".DS_Store" EXCLUDE)
file(COPY "${CMAKE_SOURCE_DIR}/resources/icon/icon.jpg" DESTINATION "${NXNOW_ROMFS}/icon")
# Phones have no trust store mbedtls can read: Mozilla's CA list, from
# https://curl.se/ca/cacert.pem (checked against its published SHA-256).
file(COPY_FILE "${CMAKE_SOURCE_DIR}/third_party/mobile/cacert-2026-12-03.pem" "${NXNOW_ROMFS}/certs/cacert.pem")
# The licences, as the Switch release carries them; the app as a whole is
# GPL-3.0 (its touch controller comes from LunaONE, see NOTICE.md).
file(COPY "${CMAKE_SOURCE_DIR}/licenses/" DESTINATION "${NXNOW_ROMFS}/licenses")
file(COPY_FILE "${CMAKE_SOURCE_DIR}/LICENSE" "${NXNOW_ROMFS}/licenses/LICENSE.txt")
file(COPY_FILE "${CMAKE_SOURCE_DIR}/NOTICE.md" "${NXNOW_ROMFS}/licenses/NOTICE.md")
add_libromfs(NxNow "${NXNOW_ROMFS}")

# Borealis's iOS code uses typeof (a GNU extension in C++).
set(CMAKE_CXX_EXTENSIONS ON)
add_subdirectory(extern/borealis/library)
set(CMAKE_CXX_EXTENSIONS OFF)
# Yoga builds with -fno-rtti and LTO, which leaves a private copy of
# std::exception's type_info in the app. Apple's libc++ compares type_info by
# address, so no catch (const std::exception&) in NxNow would match any more.
target_compile_options(yogacore PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-frtti>)
set_target_properties(yogacore PROPERTIES INTERPROCEDURAL_OPTIMIZATION OFF)

# libpeer (WebRTC), compiled directly against the prebuilt mbedtls, libsrtp,
# usrsctp and cJSON. CONFIG_AUDIO_DURATION=10: 10 ms microphone packets.
include(extern/libpeer/third_party/coreHTTP/httpFilePaths.cmake)
include(extern/libpeer/third_party/coreMQTT/mqttFilePaths.cmake)
file(GLOB NXNOW_PEER_SOURCES CONFIGURE_DEPENDS extern/libpeer/src/*.c)
add_library(peer STATIC ${NXNOW_PEER_SOURCES} ${HTTP_SOURCES} ${MQTT_SOURCES} ${MQTT_SERIALIZER_SOURCES})
target_include_directories(peer
    PUBLIC
        extern/libpeer/src
        "${NXNOW_DEPS}/include"
        "${NXNOW_DEPS}/include/cjson"
    PRIVATE
        ${HTTP_INCLUDE_PUBLIC_DIRS}
        ${MQTT_INCLUDE_PUBLIC_DIRS})
target_compile_definitions(peer PRIVATE
    CONFIG_USE_USRSCTP=1
    CONFIG_AUDIO_DURATION=10
    # Lost video packets: the GeForce NOW clients' request policy and wait.
    PEER_VIDEO_NACK_TRACKER=1
    RTP_REORDER_MAX_HOLD_MS=52
    # Room for a picture plus a retransmission at high bitrates, and an
    # SRTP replay window as deep, so retransmitted packets are accepted.
    RTP_REORDER_WINDOW=1024
    RTP_REORDER_MAX_HOLD_PACKETS=768
    PEER_SRTP_REPLAY_WINDOW=2048
    # Up to 8 MiB of socket buffer, as the systems allow.
    PEER_LARGE_UDP_RECEIVE_BUFFER=1
    HTTP_DO_NOT_USE_CUSTOM_CONFIG
    MQTT_DO_NOT_USE_CUSTOM_CONFIG)
target_compile_options(peer PRIVATE -Wno-unused-parameter -Wno-sign-compare)
target_link_libraries(peer PUBLIC
    "${NXNOW_DEPS}/lib/libsrtp2.a"
    "${NXNOW_DEPS}/lib/libusrsctp.a"
    "${NXNOW_DEPS}/lib/libmbedtls.a"
    "${NXNOW_DEPS}/lib/libmbedx509.a"
    "${NXNOW_DEPS}/lib/libmbedcrypto.a"
    "${NXNOW_DEPS}/lib/libcjson.a")

file(GLOB_RECURSE NXNOW_SOURCES CONFIGURE_DEPENDS app/src/*.cpp app/src/*.c)
# Switch-only: Deko3D and Vulkan renderers, libnx shims, FFmpeg's dav1d stubs.
list(FILTER NXNOW_SOURCES EXCLUDE REGEX "/app/src/stream/(deko3d|vulkan)/")
list(FILTER NXNOW_SOURCES EXCLUDE REGEX "/app/src/(switch_wrapper_compat\\.c|stream/ffmpeg/dav1d_stubs\\.c)$")
if (PLATFORM_IOS)
    # UIKit, Network.framework and CoreTelephony (Objective-C++).
    file(GLOB_RECURSE NXNOW_IOS_SOURCES CONFIGURE_DEPENDS app/src/*.mm)
    list(APPEND NXNOW_SOURCES ${NXNOW_IOS_SOURCES})
endif ()

if (PLATFORM_IOS)
    set(NXNOW_IOS_ASSETS "${CMAKE_SOURCE_DIR}/app/ios/Assets.xcassets")
    add_executable(NxNow MACOSX_BUNDLE ${NXNOW_SOURCES} ${NXNOW_IOS_ASSETS})
    set_source_files_properties(${NXNOW_IOS_ASSETS} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    set(NXNOW_IOS_BUNDLE_ID "io.github.kazar-root.nxnow" CACHE STRING "iOS bundle identifier")
    set(NXNOW_IOS_BUILD_NUMBER "1" CACHE STRING "iOS build number (CFBundleVersion)")
    set_target_properties(NxNow PROPERTIES
        OUTPUT_NAME NxNow
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_SOURCE_DIR}/app/ios/Info.plist.in"
        MACOSX_BUNDLE_GUI_IDENTIFIER "${NXNOW_IOS_BUNDLE_ID}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${NXNOW_VERSION}"
        MACOSX_BUNDLE_BUNDLE_VERSION "${NXNOW_IOS_BUILD_NUMBER}"
        XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "${NXNOW_IOS_BUNDLE_ID}"
        XCODE_ATTRIBUTE_TARGETED_DEVICE_FAMILY "1,2"
        XCODE_ATTRIBUTE_ASSETCATALOG_COMPILER_APPICON_NAME AppIcon
        XCODE_ATTRIBUTE_IPHONEOS_DEPLOYMENT_TARGET "${DEPLOYMENT_TARGET}"
        # Unsigned: AltStore or Sideloadly sign the IPA with the player's Apple ID.
        XCODE_ATTRIBUTE_CODE_SIGNING_ALLOWED NO
        XCODE_ATTRIBUTE_CODE_SIGNING_REQUIRED NO
        XCODE_ATTRIBUTE_CODE_SIGN_IDENTITY ""
        XCODE_ATTRIBUTE_ENABLE_BITCODE NO
        XCODE_ATTRIBUTE_DEAD_CODE_STRIPPING YES)
elseif (PLATFORM_ANDROID)
    # SDLActivity loads libSDL3.so and libmain.so, then calls SDL_main
    # (scripts/mobile/build-android-apk.sh packs both into the APK).
    add_library(NxNow SHARED ${NXNOW_SOURCES})
    set_target_properties(NxNow PROPERTIES OUTPUT_NAME main)
endif ()

target_include_directories(NxNow PRIVATE
    app/src
    "${CMAKE_SOURCE_DIR}/extern/borealis/library/lib/extern/glfw/deps"
    "${NXNOW_DEPS}/include"
    "${NXNOW_DEPS}/include/opus")

target_compile_definitions(NxNow PRIVATE
    NXNOW_MOBILE
    USE_GL_RENDERER
    HAS_SOCKLEN_T=1
    NXNOW_APP_VERSION="${NXNOW_VERSION}")

target_compile_options(NxNow PRIVATE
    -Wall
    -Wextra
    -Wno-unused-parameter
    -ffunction-sections
    -fdata-sections)

target_link_libraries(NxNow PRIVATE
    borealis
    libromfs-NxNow
    peer
    "${NXNOW_DEPS}/lib/libcurl.a"
    "${NXNOW_DEPS}/lib/libjansson.a"
    "${NXNOW_DEPS}/lib/libopus.a"
    "${NXNOW_DEPS}/lib/libavcodec.a"
    "${NXNOW_DEPS}/lib/libswresample.a"
    "${NXNOW_DEPS}/lib/libavutil.a"
    z)

if (PLATFORM_IOS)
    target_link_libraries(NxNow PRIVATE
        "-framework VideoToolbox"
        "-framework CoreMedia"
        "-framework CoreVideo"
        "-framework CoreFoundation"
        "-framework OpenGLES"
        "-framework Network"
        "-framework CoreTelephony"
        "-framework UIKit")
elseif (PLATFORM_ANDROID)
    target_link_libraries(NxNow PRIVATE android log GLESv3 EGL mediandk dl m)
    # Unused code out; SDL_main and Borealis's JNI_OnLoad stay exported.
    target_link_options(NxNow PRIVATE -Wl,--gc-sections -Wl,--no-undefined)
endif ()
