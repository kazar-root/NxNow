# NxNow v0.2h — Smoother streaming on every device

**v0.2g and earlier versions have stream anomalies.** When a video packet was lost, NxNow never got it back: the picture froze or broke up until the next full image. On Google TV and Android, the processor also decoded the video, far too slowly for most TVs. v0.2h fixes both, on **Switch, Switch 2, iPhone, iPad, Android and Google TV**. **Please update every device.**

## What's new

**On every device**

- **Lost packets come back.** When a video packet is lost, the server sends it again on a separate repair stream. Previous versions did not read that stream, so every lost packet cost a frozen picture until the next full image. NxNow now puts these packets back in place.
- **Fewer lost packets, especially on Wi-Fi.** The server now spreads each picture's packets over time instead of sending them in one burst, and the stream starts at a moderate bitrate, then climbs as far as your connection allows. NxNow asks again for missing packets the way the official apps do, and leaves more room for them to come back.
- **Sharper picture in busy scenes.** The server is asked to spend its bits where they are most visible.

**On Google TV and Android**

- **Hardware video decoding.** The TV's or phone's video chip now decodes the stream and shows each picture directly, without copies. If a chip cannot show the picture, NxNow switches back to the processor by itself.
- **Steadier Wi-Fi.** During a game, NxNow asks Android to keep Wi-Fi at full speed, without power saving or background scans. On many TVs these cause bursts of lost packets.
- **Faster recovery after a lost picture.** The video chip is no longer reset after each lost picture.
- **No battery level on a TV.** The stats overlay shows it only on devices that have a battery.

**On iPhone and iPad**

- **Lighter video.** Decoded pictures now go straight to the screen instead of being copied through memory: less work for the device and a little less delay.

**On phones, tablets and TVs**

- **Quit a game with the controller.** Hold **View + Menu** (**Select + Start** on other controllers) for **4 seconds** to end the GeForce NOW session.
- **Your microphone on a TV, phone or tablet.** With **Settings › Advanced options › Controls & audio › Microphone** on, a headset or USB microphone plugged into the device is used for voice chat, even if you plug it in during the game. If you refuse the microphone permission, NxNow stops asking until the next launch.
- **No more Switch names.** The setting is now **Swap A/B and X/Y**, and help screens and overlays name the buttons of your controller (**View**, **Menu**, **RT**…).

A wired connection (Ethernet) remains the best choice on a TV or a docked Switch: on Wi-Fi, the quality of your network still decides how many packets are lost.

## Installation / update

**Switch, Switch OLED and Switch Lite**

1. Download **NxNow.nro** below.
2. Replace the existing NRO in **sdmc:/switch/NXNow/**, keeping your account data and settings.
3. Start hbmenu in **application mode** by holding **R** while launching an installed game, then open NxNow.

**Nintendo Switch 2**

1. Download **NxNow-Switch2.nro** below.
2. Copy it to **sdmc:/switch/NXNow/NxNow.nro**, replacing the old file. Keep only one NxNow NRO in that folder.
3. Start NxNow from the Homebrew Menu. Your account and settings are kept.

**Google TV and Android TV**

1. Copy **NxNow-Android.apk** to the TV, for example with a USB drive and a file manager, or with an app such as *Send Files to TV* or *Downloader*.
2. Open it and allow that app to install unknown apps when asked.
3. Start NxNow from the home screen. It installs over v0.2g and keeps your account and settings.

**Android phones and tablets (Android 7.0 or later)**

1. Download **NxNow-Android.apk** below on your phone or tablet.
2. Open it, allow your browser or file app to install apps when Android asks, then tap **Install**. If Play Protect warns you, choose **Install anyway**.
3. Your account and settings are kept when you install over v0.2g.

The same file holds the 64-bit and the 32-bit version: Android installs the right one.

**iPhone and iPad (iOS 15 or later)**

1. Download **NxNow-iOS.ipa** below.
2. Install it with **AltStore** or **Sideloadly**, which sign it with your own Apple ID. With a free Apple ID, refresh it every 7 days.
3. Your account and settings are kept when you install over v0.2g.

**Release name: v0.2h. The application identifies this release as 0.2.7 on every device.**

The matching application source is available from this release's source-code downloads (tag v0.2.7). The FFmpeg source archive of the Switch NROs is attached below; the FFmpeg sources of the iPhone, iPad and Android versions are in the source code (`third_party/mobile/`). The iPhone, iPad and Android versions include the touch controller of LunaONE and are distributed under GPL-3.0 (see NOTICE.md).

Thank you for your feedback. Have fun!

— KazaR-RooT

## Integrity

SHA-256:

```
ed9064f734f06f7bdd0543d9af35cc2cf1a59f98fe1b75353a700e6163005b72  NxNow-iOS.ipa
02f4c919a439cf8ae9681a2dae0c1155e8400ce7af4dec6c23fb26bdc7fd6751  NxNow-Android.apk
17d349b781d6372992042ec639a4dc2d3e64788e5280706da28f9b12b0408e58  NxNow.nro
f6c86d929e5adc3253cceca21dca56cc23d0fe852e6d7672be389584e9dddc9d  NxNow-Switch2.nro
```
