# NxNow v0.2g — Android, Google TV and a smoother iPhone & iPad

This update brings NxNow to **Android phones, tablets and Google TV**, and makes the **iPhone and iPad** version much smoother. **Nothing changes on Switch and Switch 2**: their v0.2f files are included unchanged, so you can keep the version you have.

## What's new

- **NxNow on Android and Google TV.** One file, **NxNow-Android.apk**, for Android phones, tablets, Google TV and Android TV (Android 7.0 or later). The on-screen controller is the same as on iPhone and iPad. This is the first Android version: tell us how it runs on your device!
- **On a TV**, NxNow appears on the home screen with its banner. The remote moves through the menus and **Back** goes back. Play with a Bluetooth controller, as on Switch. **ZR + R3** opens the TV's keyboard to type in a game.
- **Smoother video on iPhone and iPad.** The device's video chip now decodes the stream, instead of the processor.
- **Choose your video codec on iPhone and iPad.** **Settings › Video codec**: **AV1** (default), **H.265** or **H.264**. AV1 gives the best picture for the same bitrate. It needs an iPhone 15 Pro or later, or an iPad with an M3 chip or newer. Other devices switch to H.265 by themselves, and H.264 is the last resort.
- **No more frozen picture on sign-in pages.** After a lost packet, the EA app or Battle.net window comes back within a second instead of staying frozen.
- **Clean sound on iPhone and iPad.** No more silence or clicks every few seconds. Lost video packets are now sent again by the server. The microphone's voice packets, which were malformed on iPhone and iPad, are fixed too.
- **A normal volume on phones and tablets.** The volume is now a percentage, **100 %** by default (50 % to 150 % in **Settings › Advanced options**). It is reset once to 100 % with this update.
- **Clean picture edges.** When the picture does not fill the screen, the sides stay black. Stretched pixels no longer appear on the left and right.
- **Mouse mode by default without a controller.** On a phone or tablet with no controller connected, a game starts in **Mouse** mode, ready for launcher sign-in. Connect a controller and it takes over.
- **View and Menu are now two separate buttons** on the on-screen controller. You can move, resize or hide each one on its own. If you had already moved them, each keeps its place.
- **A quick tap on View now reaches the game**, for example to open Diablo's map. Short taps on View and Menu used to be lost.
- **No more "Create Switch shortcut" button on iPhone, iPad, Android and TV.** It adds an icon to the Switch HOME menu, so it now appears only on Switch.

## Installation / update

**Android phones and tablets (Android 7.0 or later)**

1. Download **NxNow-Android.apk** below on your phone or tablet.
2. Open it, allow your browser or file app to install apps when Android asks, then tap **Install**. If Play Protect warns you, choose **Install anyway**.
3. Open NxNow and sign in to NVIDIA.

**Google TV and Android TV**

1. Copy **NxNow-Android.apk** to the TV, for example with a USB drive and a file manager, or with an app such as *Send Files to TV* or *Downloader*.
2. Open it and allow that app to install unknown apps when asked.
3. Start NxNow from the home screen, connect a Bluetooth controller, and sign in.

The same file holds the 64-bit and the 32-bit version: Android installs the right one. Future updates install over this one and keep your account and settings.

**iPhone and iPad (iOS 15 or later)**

1. Download **NxNow-iOS.ipa** below.
2. Install it with **AltStore** or **Sideloadly**, which sign it with your own Apple ID. With a free Apple ID, refresh it every 7 days.
3. Your account and settings are kept when you install over v0.2f.

**Switch, Switch OLED, Switch Lite and Switch 2**

Nothing new for Switch in this release: **NxNow.nro** and **NxNow-Switch2.nro** are the v0.2f files, unchanged. If you already have v0.2f, keep it. NxNow on Switch will announce v0.2.6 as a new version; you can ignore it.

**Release name: v0.2g. iPhone, iPad and Android version: 0.2.6. NxNow.nro and NxNow-Switch2.nro: 0.2.5 (v0.2f).**

The matching application source is available from this release's source-code downloads (tag v0.2.6). The Switch NROs come from tag v0.2.5, and their FFmpeg source archive is attached below. The FFmpeg sources of the iPhone, iPad and Android versions are in the source code (`third_party/mobile/`). The iPhone, iPad and Android versions include the touch controller of LunaONE and are distributed under GPL-3.0 (see NOTICE.md).

Thank you for your feedback. Have fun!

— KazaR-RooT

## Integrity

SHA-256:

```
79ef29b666e413c6a37cdfa552c5a3e20eff3aeeae5301736682654654753486  NxNow-iOS.ipa
5851d495fae68ed0c8faf751a20659c757686754f887c2b73944cdc867084da5  NxNow-Android.apk
5de81eb55bf30fc74e79a582ff9311622e887aec01e76f26102defbde26b1855  NxNow.nro
7a244f6929064489e288241ca0bd03992bb82a0dc282afb8bf21048d935458b4  NxNow-Switch2.nro
```
