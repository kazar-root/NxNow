# NxNow v0.2j — Your network in the top bar

A small update to v0.2i, which brought the purple keyboard to every device.

## What's new

- **Your network in the top bar, on phones, tablets and TVs.** Before, the top bar of the library showed grey bars and a dash on iPhone, iPad, Android and Google TV. It now shows **Wi-Fi**, **LAN** (cable), or the mobile network (**5G**, **4G**…), with the signal's bars.
- **On Android and Google TV**, the bars show the Wi-Fi or mobile signal strength.
- **On iPhone and iPad**, Apple gives apps no signal strength. NxNow reads the bars from iOS's own status bar. If your iOS version doesn't provide them, only the network's name is shown.
- Switch and Switch 2 are unchanged. Their files are rebuilt as 0.2.9.

## From v0.2i

**On every device**

- **The purple keyboard.** **ZR + R3** (**RT + R3** on other controllers) opens NxNow's own keyboard over the game. On Switch and Switch 2, it replaces the Switch keyboard. Move with the D-pad or the left stick. **A** types, **B** deletes, **X** adds a space, **Y** switches capitals and **L3** shows the symbols (@#&). **+** (**Menu**) sends Enter and **−** (**View**) closes it. In World of Warcraft, **ZR + R3** opens the chat with the keyboard: **+** sends your message and **−** cancels it.
- **Your game's layout.** Only the characters your game's keyboard layout can type are shown, so an AZERTY game gets an AZERTY keyboard.
- **Size and opacity in the game.** **L / R** (**LB / RB**) change its opacity and **ZL / ZR** (**LT / RT**) its size. They are also in **Settings › Advanced options › Virtual keyboard** and are kept for next time.
- **Type with your fingers.** On a touchscreen, and on the Switch in handheld mode, a key types as soon as your finger lands on it. Hold the line of text or the keyboard's edge for **3 seconds** (a purple bar fills), then drag it anywhere: it stays there.
- **World of Warcraft follows your setting.** A/B and X/Y are no longer swapped by force in WoW. **Button mapping** on Switch, and **Swap A/B and X/Y** on phones, tablets and TVs, now decide in every game, WoW included. The right choice depends on your controller.

**On iPhone, iPad and Android phones and tablets**

- **A nicer touch-controller editor.** Hold the controller button at the top of the screen: a purple window sets the size and opacity of each control with sliders and round − / + buttons, and the selected control is outlined in purple.
- **The window stays put.** It no longer moves when you change the size. Hold it for 3 seconds to move it, and set its own size and opacity with the buttons around **This window**.
- **The keyboard button's opacity setting is gone**: the keyboard has its own size and opacity instead.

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
3. Start NxNow from the home screen. It installs over v0.2i and keeps your account and settings.

**Android phones and tablets (Android 7.0 or later)**

1. Download **NxNow-Android.apk** below on your phone or tablet.
2. Open it, allow your browser or file app to install apps when Android asks, then tap **Install**. If Play Protect warns you, choose **Install anyway**.
3. Your account and settings are kept when you install over v0.2i.

The same file holds the 64-bit and the 32-bit version: Android installs the right one.

**iPhone and iPad (iOS 15 or later)**

1. Download **NxNow-iOS.ipa** below.
2. Install it with **AltStore** or **Sideloadly**, which sign it with your own Apple ID. With a free Apple ID, refresh it every 7 days.
3. Your account and settings are kept when you install over v0.2i.

**Release name: v0.2j. The application identifies this release as 0.2.9 on every device.**

The matching application source is available from this release's source-code downloads (tag v0.2.9). The FFmpeg source archive of the Switch NROs is attached below; the FFmpeg sources of the iPhone, iPad and Android versions are in the source code (`third_party/mobile/`). Every version now includes the purple keyboard of LunaONE, and the iPhone, iPad and Android versions its touch controller; all are distributed under GPL-3.0 (see NOTICE.md).

Thank you for your feedback. Have fun!

— KazaR-RooT

## Integrity

SHA-256:

```
a9ea57b41dadcc92b4972f5e8325040cfd1ffd716440a965e5d6de0b776948fb  NxNow-iOS.ipa
26cc6c5726f2cd7cf9b4fb6167440922596f926272435f276f112ae1a69201e7  NxNow-Android.apk
ad4a829eb576b85b828609d4f46fe30da90677812a55d9e384cee96e2b428aab  NxNow.nro
05724444f8d07ec01006d0dd2ff892e1c69deaf9c82299f4333a4bd77fe56230  NxNow-Switch2.nro
```
