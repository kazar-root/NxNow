cmake_minimum_required(VERSION 3.18)

# -DPLATFORM_IOS=ON or -DPLATFORM_ANDROID=ON builds the phone and tablet
# versions (cmake/mobile.cmake): Borealis on SDL3 and OpenGL ES.
option(PLATFORM_IOS "Build for iPhone and iPad" OFF)
option(PLATFORM_ANDROID "Build for Android" OFF)
if (PLATFORM_IOS OR PLATFORM_ANDROID)
    set(NXNOW_MOBILE ON)
    include("${CMAKE_CURRENT_LIST_DIR}/cmake/mobile-toolchain.cmake")
else ()
if (NOT DEFINED ENV{DEVKITPRO})
    message(FATAL_ERROR "DEVKITPRO is not set. Install devkitPro and export DEVKITPRO before building.")
endif ()

set(DEVKITPRO $ENV{DEVKITPRO})
# -DPLATFORM_SWITCH2=ON builds the Switch 2 version with libounce and OunceVK (Vulkan) in
# place of libnx and deko3d. Use a separate build directory (scripts/build-switch2.sh).
option(PLATFORM_SWITCH2 "Build for Switch 2 (libounce, Vulkan)" OFF)
if (PLATFORM_SWITCH2)
    set(CMAKE_TOOLCHAIN_FILE ${DEVKITPRO}/libounce/cmake/Switch2.cmake CACHE FILEPATH "Switch 2 toolchain (libounce)")
else ()
    set(CMAKE_TOOLCHAIN_FILE ${DEVKITPRO}/cmake/Switch.cmake CACHE FILEPATH "devkitPro Switch toolchain")
endif ()
endif ()

project(NxNow LANGUAGES C CXX)

# Keep the builder's local paths out of published binaries (see cmake/nxnow-path-map.cmake).
set(NXNOW_PATH_MAP_FROM "${CMAKE_SOURCE_DIR}")
include("${CMAKE_SOURCE_DIR}/cmake/nxnow-path-map.cmake")

set(NXNOW_VERSION "0.2.8" CACHE STRING "NxNow application version")
if (NOT NXNOW_VERSION MATCHES "^[0-9]+\\.[0-9]+(\\.[0-9]+)?$")
    message(FATAL_ERROR "NXNOW_VERSION must use major.minor or major.minor.patch format")
endif ()

if (NXNOW_MOBILE)
    include("${CMAKE_SOURCE_DIR}/cmake/mobile.cmake")
    return()
endif ()

set(PLATFORM_SWITCH ON)
set(USE_GLFW OFF CACHE BOOL "Disable GLFW for unified Deko3D" FORCE)
if (PLATFORM_SWITCH2)
    # Switch 2: Borealis draws with Vulkan, SDL3 only provides the native window,
    # and video is decoded in software (no NVDEC path through libounce).
    set(USE_DEKO3D OFF CACHE BOOL "No Deko3D on Switch 2" FORCE)
    set(BOREALIS_USE_DEKO3D OFF CACHE BOOL "No Deko3D on Switch 2" FORCE)
    set(BOREALIS_USE_VULKAN ON CACHE BOOL "Borealis Vulkan driver on Switch 2" FORCE)
    set(USE_SDL3 ON CACHE BOOL "SDL3 window on Switch 2" FORCE)
else ()
    # One Deko3D application supports both NVDEC zero-copy and software-decoded
    # YUV uploads. Decoder selection is a runtime setting rather than a build type.
    set(USE_DEKO3D ON CACHE BOOL "Use Deko3D on Switch" FORCE)
    set(BOREALIS_USE_DEKO3D ON CACHE BOOL "Use Borealis Deko3D driver" FORCE)
endif ()
set(USE_GLES2 OFF CACHE BOOL "Disable GLES for unified Deko3D" FORCE)
set(USE_SDL2 OFF)
set(USE_GLES3 OFF CACHE BOOL "Disable OpenGL ES 3 on Switch")
set(BRLS_UNITY_BUILD OFF CACHE BOOL "Disable Borealis unity builds")
set(FMT_OS OFF CACHE BOOL "Disable fmt OS-specific APIs for devkitA64")

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(PkgConfig REQUIRED)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
pkg_check_modules(CURL REQUIRED IMPORTED_TARGET libcurl)
pkg_check_modules(JANSSON REQUIRED IMPORTED_TARGET jansson)
# Microphone: libopus encodes the voice (the console's hwopus only decodes).
pkg_check_modules(OPUS REQUIRED IMPORTED_TARGET opus)

if (PLATFORM_SWITCH2)
    # Borealis's Switch 2 window comes from XITRIX's SDL fork, at the commit
    # Moonlight-Switch uses. Borealis does not add its own copy when SDL3::SDL3 exists.
    include(FetchContent)
    FetchContent_Declare(SDL3
        URL https://github.com/XITRIX/SDL/archive/cca2894a6791954a1bbe5a5b502c6b6322535c58.tar.gz
        URL_HASH SHA256=bb14e2a21a40c5a62539b85228a2725bc9c2519c993267c834188dae1498bc38)
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
    set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
    set(SDL_TESTS OFF CACHE BOOL "" FORCE)
    foreach (feature OPENGL OPENGLES OPENGL_EGL VULKAN GPU RENDER_GPU)
        set(SDL_${feature} OFF CACHE BOOL "" FORCE)
    endforeach ()
    set(CMAKE_DISABLE_PRECOMPILE_HEADERS ON)
    FetchContent_MakeAvailable(SDL3)
    add_compile_definitions(PLATFORM_SWITCH PLATFORM_SWITCH2)
endif ()

add_subdirectory(extern/borealis/library)
add_subdirectory(extern/libpeer)
# The voice is sent in 10 ms Opus packets: libpeer advances the RTP
# timestamp of its audio sender by this duration. NxNow sent no audio before.
target_compile_definitions(peer PRIVATE CONFIG_AUDIO_DURATION=10)
# Lost video packets, as on phones (cmake/mobile.cmake): the GeForce NOW
# clients' request policy and 52 ms wait, room for a picture plus a
# retransmission, an SRTP replay window as deep, and a larger socket buffer
# where the system allows it.
target_compile_definitions(peer PRIVATE
    PEER_VIDEO_NACK_TRACKER=1
    RTP_REORDER_MAX_HOLD_MS=52
    RTP_REORDER_WINDOW=1024
    RTP_REORDER_MAX_HOLD_PACKETS=768
    PEER_SRTP_REPLAY_WINDOW=2048
    PEER_LARGE_UDP_RECEIVE_BUFFER=1)

target_include_directories(borealis SYSTEM AFTER PUBLIC ${DEVKITPRO}/portlibs/switch/include)

file(GLOB_RECURSE APP_SOURCES CONFIGURE_DEPENDS
    app/src/*.cpp
    app/src/*.c
)

set(PLATFORM_SOURCES)

if (PLATFORM_SWITCH)
    list(APPEND PLATFORM_SOURCES
        extern/borealis/library/lib/platforms/switch/switch_wrapper.c
    )
endif ()

add_executable(${PROJECT_NAME} ${APP_SOURCES} ${PLATFORM_SOURCES})

target_include_directories(${PROJECT_NAME}
    PRIVATE
        app/src
        ${CMAKE_CURRENT_SOURCE_DIR}/extern/borealis/library/lib/extern/glfw/deps
        ${CMAKE_CURRENT_SOURCE_DIR}/extern/ffmpeg/include
        ${CMAKE_CURRENT_SOURCE_DIR}/extern/libpeer/src
        ${CMAKE_CURRENT_SOURCE_DIR}/extern/libpeer/third_party/mbedtls/include
)

# Prefer the in-tree libpeer mbedtls/srtp build over portlibs copies that
# share the same -lmbedtls/-lmbedcrypto names.
target_link_directories(${PROJECT_NAME}
    BEFORE PRIVATE
        ${CMAKE_BINARY_DIR}/dist/lib
        ${CMAKE_CURRENT_SOURCE_DIR}/extern/ffmpeg/lib
)

target_compile_definitions(${PROJECT_NAME} PRIVATE
    PLATFORM_SWITCH
    __SWITCH__
    HAS_SOCKLEN_T=1
    NXNOW_APP_VERSION="${NXNOW_VERSION}"
)
if (PLATFORM_SWITCH2)
    target_compile_definitions(${PROJECT_NAME} PRIVATE
        PLATFORM_SWITCH2 BOREALIS_USE_VULKAN VK_USE_PLATFORM_VI_NN)

    # Vulkan video shaders, as SPIR-V in a generated header.
    find_program(NXNOW_GLSLANG NAMES glslangValidator REQUIRED)
    set(VIDEO_SPIRV_DIR "${CMAKE_BINARY_DIR}/video_spirv")
    set(VIDEO_SPIRV_HEADER "${VIDEO_SPIRV_DIR}/nxnow_video_spirv.hpp")
    set(VIDEO_SHADER_DIR "${CMAKE_CURRENT_SOURCE_DIR}/app/src/stream/vulkan")
    add_custom_command(
        OUTPUT "${VIDEO_SPIRV_HEADER}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${VIDEO_SPIRV_DIR}"
        COMMAND ${NXNOW_GLSLANG} -V --target-env vulkan1.1 -S vert --vn nxnow_video_vsh
            -o "${VIDEO_SPIRV_DIR}/vsh.inc" "${VIDEO_SHADER_DIR}/video_vsh.glsl"
        COMMAND ${NXNOW_GLSLANG} -V --target-env vulkan1.1 -S frag --vn nxnow_video_fsh
            -o "${VIDEO_SPIRV_DIR}/fsh.inc" "${VIDEO_SHADER_DIR}/video_fsh.glsl"
        COMMAND ${NXNOW_GLSLANG} -V --target-env vulkan1.1 -S frag --vn nxnow_video_texel_fsh
            -DTEXEL_BUFFER_SAMPLING=1 -o "${VIDEO_SPIRV_DIR}/texel_fsh.inc" "${VIDEO_SHADER_DIR}/video_fsh.glsl"
        COMMAND ${CMAKE_COMMAND} -DOUT=${VIDEO_SPIRV_HEADER} -DDIR=${VIDEO_SPIRV_DIR}
            -P "${CMAKE_CURRENT_SOURCE_DIR}/scripts/switch2_spirv_header.cmake"
        DEPENDS "${VIDEO_SHADER_DIR}/video_vsh.glsl" "${VIDEO_SHADER_DIR}/video_fsh.glsl"
            scripts/switch2_spirv_header.cmake
        VERBATIM)
    add_custom_target(NxNow_video_spirv DEPENDS "${VIDEO_SPIRV_HEADER}")
    add_dependencies(${PROJECT_NAME} NxNow_video_spirv)
    target_include_directories(${PROJECT_NAME} PRIVATE "${VIDEO_SPIRV_DIR}")
elseif (PLATFORM_SWITCH)
    target_compile_definitions(${PROJECT_NAME} PRIVATE USE_DK_RENDERER BOREALIS_USE_DEKO3D NXNOW_ENABLE_NVDEC)
    find_program(NX_UAM_EXE NAMES uam HINTS "${DEVKITPRO}/tools/bin")
    if (NOT NX_UAM_EXE)
        message(FATAL_ERROR "uam is required for the NVDEC/Deko3D video shaders")
    endif ()
    file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/nxnow-shaders")
    set(BOREALIS_DEKO_SHADER_DIR
        "${CMAKE_CURRENT_SOURCE_DIR}/extern/borealis/library/lib/extern/nanovg/deko3d/shaders")
    execute_process(COMMAND ${NX_UAM_EXE} -s vert
        -o "${CMAKE_BINARY_DIR}/nxnow-shaders/fill_vsh.dksh"
        "${BOREALIS_DEKO_SHADER_DIR}/fill_vsh.glsl"
        COMMAND_ERROR_IS_FATAL ANY)
    execute_process(COMMAND ${NX_UAM_EXE} -s frag
        -o "${CMAKE_BINARY_DIR}/nxnow-shaders/fill_aa_fsh.dksh"
        "${BOREALIS_DEKO_SHADER_DIR}/fill_aa_fsh.glsl"
        COMMAND_ERROR_IS_FATAL ANY)
    execute_process(COMMAND ${NX_UAM_EXE} -s frag
        -o "${CMAKE_BINARY_DIR}/nxnow-shaders/fill_fsh.dksh"
        "${BOREALIS_DEKO_SHADER_DIR}/fill_fsh.glsl"
        COMMAND_ERROR_IS_FATAL ANY)
    execute_process(COMMAND ${NX_UAM_EXE} -s vert
        -o "${CMAKE_BINARY_DIR}/nxnow-shaders/nxnow_video_vsh.dksh"
        "${CMAKE_CURRENT_SOURCE_DIR}/app/src/stream/deko3d/basic_vsh.glsl"
        COMMAND_ERROR_IS_FATAL ANY)
    execute_process(COMMAND ${NX_UAM_EXE} -s frag
        -o "${CMAKE_BINARY_DIR}/nxnow-shaders/nxnow_video_fsh.dksh"
        "${CMAKE_CURRENT_SOURCE_DIR}/app/src/stream/deko3d/texture_fsh.glsl"
        COMMAND_ERROR_IS_FATAL ANY)
endif ()

target_compile_options(${PROJECT_NAME}
    PRIVATE
        -Wall
        -Wextra
        -Wno-unused-parameter
        -ffunction-sections
        -fdata-sections
)

target_link_libraries(${PROJECT_NAME}
    PRIVATE
        borealis
        PkgConfig::CURL
        PkgConfig::JANSSON
        PkgConfig::OPUS
        peer
        -lavformat
        -lavcodec
        -lavutil
        -lswresample
        z
)

set(PROJECT_AUTHOR "KazaR-RooT")
set(PROJECT_VERSION_STRING "${NXNOW_VERSION}")
set(PROJECT_TITLEID "05004F4E4F575358")
set(PROJECT_ICON ${CMAKE_CURRENT_SOURCE_DIR}/resources/icon/nxnow-icon.jpg)
set(PROJECT_ROMFS_DIR ${CMAKE_BINARY_DIR}/romfs)

# HOME Menu shortcuts are not offered on Switch 2: installing one needs
# Atmosphère's signature patches. Only the Switch build carries their NROs.
set(NXNOW_NRO_DEPENDS ${PROJECT_NAME})
set(NXNOW_ROMFS_PLATFORM)
if (NOT PLATFORM_SWITCH2)
add_executable(NXNowShortcut app/shortcut/main.c)
target_compile_options(NXNowShortcut PRIVATE -Wall -Wextra -Werror)

add_custom_target(NXNowShortcut.nro
    DEPENDS NXNowShortcut
    COMMAND ${NX_NACPTOOL_EXE}
        --create
        "NxNow Shortcut"
        "${PROJECT_AUTHOR}"
        "${PROJECT_VERSION_STRING}"
        NXNowShortcut.nacp
        --titleid=05004F4E53484F52
    COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/scripts/fill-nacp-languages.py
        NXNowShortcut.nacp
    COMMAND ${NX_ELF2NRO_EXE}
        NXNowShortcut.elf
        NXNowShortcut.nro
        --icon=${PROJECT_ICON}
        --nacp=NXNowShortcut.nacp
)
list(APPEND NXNOW_NRO_DEPENDS NXNowShortcut.nro)
set(NXNOW_ROMFS_PLATFORM
    COMMAND ${CMAKE_COMMAND} -E make_directory ${PROJECT_ROMFS_DIR}/shortcut
    COMMAND ${CMAKE_COMMAND} -E copy
        ${CMAKE_BINARY_DIR}/NXNowShortcut.nro
        ${PROJECT_ROMFS_DIR}/shortcut/NXNowShortcut.nro
    COMMAND ${CMAKE_COMMAND} -E copy
        ${CMAKE_CURRENT_SOURCE_DIR}/tools/nxnow-forwarder-installer/nxnow-forwarder-installer.nro
        ${PROJECT_ROMFS_DIR}/shortcut/NXNowForwarderInstaller.nro
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_BINARY_DIR}/nxnow-shaders
        ${PROJECT_ROMFS_DIR}/shaders)
endif ()

add_custom_target(${PROJECT_NAME}.nro
    DEPENDS ${NXNOW_NRO_DEPENDS}
    COMMAND ${NX_NACPTOOL_EXE}
        --create
        "NxNow"
        "${PROJECT_AUTHOR}"
        "${PROJECT_VERSION_STRING}"
        ${PROJECT_NAME}.nacp
        --titleid=${PROJECT_TITLEID}
    COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/scripts/fill-nacp-languages.py
        ${PROJECT_NAME}.nacp
    COMMAND ${CMAKE_COMMAND} -E remove_directory ${PROJECT_ROMFS_DIR}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${PROJECT_ROMFS_DIR}/img
    COMMAND ${CMAKE_COMMAND} -E make_directory ${PROJECT_ROMFS_DIR}/licenses
    COMMAND ${CMAKE_COMMAND} -E copy
        ${CMAKE_CURRENT_SOURCE_DIR}/LICENSE
        ${PROJECT_ROMFS_DIR}/licenses/LICENSE.txt
    COMMAND ${CMAKE_COMMAND} -E copy
        ${CMAKE_CURRENT_SOURCE_DIR}/tools/nxnow-forwarder-installer/LICENSE
        ${PROJECT_ROMFS_DIR}/licenses/forwarder-LICENSE.txt
    COMMAND ${CMAKE_COMMAND} -E copy
        ${CMAKE_CURRENT_SOURCE_DIR}/tools/nxnow-forwarder-installer/THIRD_PARTY.md
        ${PROJECT_ROMFS_DIR}/licenses/forwarder-components.md
    COMMAND ${CMAKE_COMMAND} -E copy
        ${CMAKE_CURRENT_SOURCE_DIR}/resources/credits.txt
        ${PROJECT_ROMFS_DIR}/credits.txt
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_CURRENT_SOURCE_DIR}/resources/font
        ${PROJECT_ROMFS_DIR}/font
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_CURRENT_SOURCE_DIR}/resources/certs
        ${PROJECT_ROMFS_DIR}/certs
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_CURRENT_SOURCE_DIR}/resources/i18n
        ${PROJECT_ROMFS_DIR}/i18n
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_CURRENT_SOURCE_DIR}/resources/icon
        ${PROJECT_ROMFS_DIR}/icon
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_CURRENT_SOURCE_DIR}/resources/img
        ${PROJECT_ROMFS_DIR}/img
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_CURRENT_SOURCE_DIR}/resources/material
        ${PROJECT_ROMFS_DIR}/material
    ${NXNOW_ROMFS_PLATFORM}
    COMMAND ${NX_ELF2NRO_EXE}
        ${PROJECT_NAME}.elf
        ${PROJECT_NAME}.nro
        --icon=${PROJECT_ICON}
        --nacp=${PROJECT_NAME}.nacp
        --romfsdir=${PROJECT_ROMFS_DIR}
)
