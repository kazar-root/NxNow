# NxNow v0.2f — Nintendo Switch 2, iPhone, iPad and microphone

This update brings **new platforms**: **Nintendo Switch 2** and **iPhone & iPad**, plus **microphone support** for voice chat in your games. **Android is coming in a next update.** All v0.2e improvements are included.

## What's new

- **A Nintendo Switch 2 version.** Download **NxNow-Switch2.nro** for a Switch 2. **NxNow.nro** remains the version for Switch, Switch OLED and Switch Lite.
- **NxNow on iPhone and iPad, with a virtual gamepad.** An on-screen controller lets you **play GeForce NOW games without a controller, using only your touchscreen**, in addition to the Switch version! A Bluetooth or USB controller works too: the on-screen one steps aside while it is connected.
- **A touch controller you can make your own.** Xbox layout with two sticks, D-pad, A B X Y, bumpers, triggers, View and Menu. Hold the small controller button at the top of the screen to move, resize or hide each control. Size, opacity, the buttons at the top and the **Screen notch** option are in **Settings › Advanced options**.
- **Sign in to launchers by touch.** **Mouse** and **Touch**, at the top of the screen, turn your finger into the mouse for the EA app, Battle.net and other launchers. **ABC** opens your device's keyboard. Hold **View + Menu** to leave the game.
- **Microphone support.** On Switch, connect a headset with a microphone to the console; on a phone or tablet, its own microphone or headset is used. Then set **Settings › Advanced options › Controls & audio › Microphone** to **Enabled**. Your voice is sent to the game from the next launch. In the game's voice-chat options, choose the default microphone.
- **The microphone is off by default.** Nothing is captured until you turn it on, and only while a game is streaming. Every version includes it. If the headset is connected after the game starts, NxNow detects it within a few seconds.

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

**iPhone and iPad (iOS 15 or later)**

1. Download **NxNow-iOS.ipa** below.
2. Install it with **AltStore** or **Sideloadly**, which sign it with your own Apple ID. With a free Apple ID, refresh it every 7 days.
3. Open NxNow and sign in to NVIDIA.

**Release name: v0.2f. App and hbmenu version: 0.2.5.**

The matching application source is available from this release's source-code downloads. The FFmpeg source archive and third-party notices are retained for the bundled dependencies. The iPhone and iPad version includes the touch controller of LunaONE and is distributed under GPL-3.0 (see NOTICE.md).

Thank you for your feedback. Have fun!

— KazaR-RooT

## Integrity

SHA-256:

```
5de81eb55bf30fc74e79a582ff9311622e887aec01e76f26102defbde26b1855  NxNow.nro
7a244f6929064489e288241ca0bd03992bb82a0dc282afb8bf21048d935458b4  NxNow-Switch2.nro
28a0d251760d556cb55be835c3fbe9838dbea17171a8a99a96a5228137444bb4  NxNow-iOS.ipa
```
