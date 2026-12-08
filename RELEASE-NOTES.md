# NxNow v0.2f — Nintendo Switch 2 version and microphone support

This update brings **a version of NxNow for Nintendo Switch 2** and **microphone support** for voice chat in your games. All v0.2e improvements are included.

## What's new

- **A Nintendo Switch 2 version.** Download **NxNow-Switch2.nro** for a Switch 2. **NxNow.nro** remains the version for Switch, Switch OLED and Switch Lite.
- **Microphone support.** Connect a headset with a microphone to the console, then set **Settings › Advanced options › Controls & audio › Microphone** to **Enabled**. Your voice is sent to the game from the next launch. In the game's voice-chat options, choose the default microphone.
- **The microphone is off by default.** Nothing is captured until you turn it on, and only while a game is streaming. Both versions include it. If the headset is connected after the game starts, NxNow detects it within a few seconds.

## On Nintendo Switch 2

- NxNow needs a Switch 2 homebrew environment that runs Switch 2 NROs in application mode, such as KaiHEN title takeover with the Homebrew Menu.
- Video is decoded by the console's processor and drawn with Vulkan. The **Quality** profile streams in 1080p at 60 FPS.
- The interface follows the console's display: 1080p in handheld mode, and the TV output when docked.
- HOME Menu shortcuts are not available on Switch 2: installing them needs Atmosphère's signature patches.

## Installation / update

**Switch, Switch OLED and Switch Lite**

1. Download **NxNow.nro** below.
2. Replace the existing NRO in **sdmc:/switch/NXNow/**, keeping your account data and settings.
3. Start hbmenu in **application mode** by holding **R** while launching an installed game, then open NxNow.

**Nintendo Switch 2**

1. Download **NxNow-Switch2.nro** below.
2. Copy it to **sdmc:/switch/NXNow/NxNow.nro**. Keep only one NxNow NRO in that folder.
3. Start NxNow from the Homebrew Menu and sign in.

**Release name: v0.2f. App and hbmenu version: 0.2.5.**

The matching application source is available from this release's source-code downloads. The FFmpeg source archive and third-party notices are retained for the bundled dependencies.

Thank you for your feedback. Have fun!

— KazaR-RooT

## Integrity

SHA-256:

```
NXNOW_SHA256  NxNow.nro
NXNOW_SWITCH2_SHA256  NxNow-Switch2.nro
```
