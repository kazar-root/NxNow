# Included before project() for -DPLATFORM_IOS=ON and -DPLATFORM_ANDROID=ON.
# Borealis chooses the toolchain, SDL3 and OpenGL ES; the C libraries come
# prebuilt from scripts/mobile/build-deps-*.sh (NXNOW_MOBILE_DEPS).

get_filename_component(BOREALIS_LIBRARY "${CMAKE_CURRENT_LIST_DIR}/../extern/borealis/library" ABSOLUTE)
include("${BOREALIS_LIBRARY}/cmake/commonOption.cmake")

set(NXNOW_MOBILE_DEPS "" CACHE PATH "Prefix with the libraries built by scripts/mobile/build-deps-*.sh")
if (NOT EXISTS "${NXNOW_MOBILE_DEPS}/lib/libcurl.a")
    message(FATAL_ERROR "Set NXNOW_MOBILE_DEPS to the prefix built by scripts/mobile/build-deps-ios.sh "
        "or build-deps-android.sh (it must contain lib/libcurl.a).")
endif ()

if (PLATFORM_IOS)
    # ios.toolchain.cmake: PLATFORM=OS64 (iPhone/iPad) or SIMULATORARM64.
    set(PLATFORM "OS64" CACHE STRING "OS64 for devices, SIMULATORARM64 for the Simulator")
    set(DEPLOYMENT_TARGET "15.0" CACHE STRING "Oldest iOS version supported")
    set(ENABLE_BITCODE OFF CACHE BOOL "" FORCE)
    # Borealis's iOS controller code (ios_darwin.mm) uses __weak references.
    set(ENABLE_ARC ON CACHE BOOL "" FORCE)
endif ()
if (PLATFORM_ANDROID)
    # The NDK's toolchain (Borealis would otherwise pick vcpkg's).
    if (NOT CMAKE_TOOLCHAIN_FILE MATCHES "android\\.toolchain\\.cmake$")
        message(FATAL_ERROR "Pass -DCMAKE_TOOLCHAIN_FILE=<Android NDK>/build/cmake/android.toolchain.cmake")
    endif ()
    set(ANDROID_ABI "arm64-v8a" CACHE STRING "Android ABI")
    set(ANDROID_PLATFORM "android-24" CACHE STRING "Oldest Android version supported (7.0)")
endif ()
set(USE_GLES3 ON CACHE BOOL "OpenGL ES 3.0" FORCE)
set(USE_SDL3 ON CACHE BOOL "SDL3 window, input and audio" FORCE)
set(BRLS_UNITY_BUILD OFF CACHE BOOL "Disable Borealis unity builds")

include("${BOREALIS_LIBRARY}/cmake/toolchain.cmake")
