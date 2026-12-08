# Building NxNow for iPhone and iPad

The iPhone and iPad version shares the Switch application code (an Android version is in preparation). Borealis runs
on SDL3 and OpenGL ES 3, video is decoded in software by FFmpeg (H.264 and HEVC)
and drawn by `GLVideoRenderer`, audio and the microphone go through SDL3, and
the RomFS resources are embedded with libromfs. The CMake entry points are
`cmake/mobile-toolchain.cmake` and `cmake/mobile.cmake`.

The touch controller (`app/src/input/touch_gamepad.*`, `touch_pad_paint.hpp`)
comes from LunaONE under GPL-3.0-only, so this build is distributed under
GPL-3.0 (see [NOTICE.md](../NOTICE.md)).

Dependency sources are vendored in `third_party/mobile/` (FFmpeg 7.1.2, curl
8.16.0, opus 1.6.1, jansson 2.14, XITRIX's SDL3 fork) and
`extern/libpeer/third_party/` (mbedtls, libsrtp, usrsctp, cJSON). Work and
prefix directories must not contain spaces.

## libromfs generator

The build embeds the resources with Borealis's libromfs. Build its generator
for the computer once and pass it as `LIBROMFS_PREBUILT_GENERATOR`:

```sh
cmake -S extern/borealis/library/lib/extern/libromfs/generator -B /tmp/romfs-gen -G Ninja
cmake --build /tmp/romfs-gen
```

## iPhone and iPad (macOS, Xcode)

```sh
scripts/mobile/build-deps-ios.sh iphoneos /tmp/nxnow-ios /tmp/nxnow-ios/prefix
cmake -S . -B /tmp/nxnow-ios/app -G Xcode -DPLATFORM_IOS=ON -DPLATFORM=OS64 \
    -DNXNOW_MOBILE_DEPS=/tmp/nxnow-ios/prefix \
    -DLIBROMFS_PREBUILT_GENERATOR=/tmp/romfs-gen/libromfs-generator
xcodebuild -project /tmp/nxnow-ios/app/NxNow.xcodeproj -scheme NxNow -configuration Release \
    -sdk iphoneos CODE_SIGNING_ALLOWED=NO build
```

The app is built unsigned; AltStore or Sideloadly sign it with the player's
Apple ID. To make an IPA, put `NxNow.app` in a `Payload` folder and zip it.
Use `iphonesimulator` and `-DPLATFORM=SIMULATORARM64` for the Simulator.
