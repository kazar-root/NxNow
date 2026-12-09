<div align="center">

<img src="resources/icon/nxnow-logo-original.png" alt="NxNow logo" width="240" />

# V0.2j NxNow

### Your PC games. Your Nintendo Switch. Anywhere.

**A fresh way to enjoy GeForce NOW on Nintendo Switch.**

**The best way to play WoW Forever on Nintendo Switch right now! Have fun!**

**Now also on Nintendo Switch 2, iPhone, iPad, Android and Google TV.**

Beautiful design · Multilingual experience · Controller-first navigation · Cloud gaming on the go

[**Download NxNow**](https://github.com/kazar-root/NxNow/releases) · [**Report an issue**](https://github.com/kazar-root/NxNow/issues) · [**Discover LunaNX**](https://github.com/kazar-root/LunaNX)

</div>

---

## What's new in v0.2j

**Your network in the top bar, on phones, tablets and TVs.** Before, the library's top bar showed grey bars and a dash on iPhone, iPad, Android and Google TV. It now shows **Wi-Fi**, **LAN** or the mobile network (**5G**, **4G**…), with the signal's bars.

- **On Android and Google TV**, the bars show the Wi-Fi or mobile signal strength.
- **On iPhone and iPad**, the bars come from iOS's own status bar. Apple gives apps no signal strength, so if your iOS doesn't provide the bars, only the network's name is shown.

Switch and Switch 2 are unchanged. **The application identifies this release as 0.2.9 on every device.**

> **Have fun!**

## What's new in v0.2i

**A new keyboard on every device, and World of Warcraft follows your button setting.** On **Switch, Switch 2, iPhone, iPad, Android and Google TV**.

- **The purple keyboard, everywhere.** **ZR + R3** (**RT + R3** on other controllers) now opens NxNow's own keyboard over the game, on every device. It replaces the Switch keyboard. Move with the D-pad or the left stick. **A** types, **B** deletes, **X** adds a space, **Y** switches capitals and **L3** shows the symbols (@#&). **+** (**Menu**) sends Enter and **−** (**View**) closes it. Only the characters your game's keyboard layout can type are shown, so an AZERTY game gets an AZERTY keyboard.
- **Make it yours.** **L / R** (**LB / RB**) change its opacity and **ZL / ZR** (**LT / RT**) its size, right in the game. They are also in **Settings › Advanced options › Virtual keyboard** and are kept for next time.
- **Type with your fingers.** On a touchscreen, and on the Switch in handheld mode, a key types as soon as your finger lands on it. Hold the line of text or the keyboard's edge for **3 seconds** (a purple bar fills), then drag it anywhere: it stays there.
- **World of Warcraft follows your setting.** A/B and X/Y are no longer swapped by force in WoW: **Button mapping** on Switch, and **Swap A/B and X/Y** on phones, tablets and TVs, now decide in every game, WoW included. The right choice depends on your controller.
- **A nicer touch-controller editor.** Hold the controller button at the top of the screen: a purple window sets the size and opacity of each control with sliders and round − / + buttons. It no longer moves when you change the size, a 3-second hold moves it, and it has its own size and opacity (**This window**).

**The application identifies this release as 0.2.8 on every device, Switch and Switch 2 included.**

> **Have fun!**

## What's new in v0.2h

**Smoother streaming on every device: Switch, Switch 2, iPhone, iPad, Android and Google TV.** **v0.2g and earlier versions have stream anomalies**: a lost video packet was never recovered, so the picture froze until the next full image, and Google TV and Android decoded the video on the processor, far too slowly for most TVs. Please update every device.

- **Lost packets come back.** The server resends lost video packets on a separate repair stream, which NxNow now reads on every device: a lost packet no longer freezes the picture until the next full image.
- **Fewer lost packets, especially on Wi-Fi.** The server spreads each picture's packets over time, the stream starts at a moderate bitrate and climbs as far as the connection allows, and missing packets are asked for again the way the official apps do.
- **Hardware video decoding on Google TV and Android.** The video chip decodes the stream and shows each picture directly, without copies, instead of the processor. If a chip cannot show the picture, NxNow switches back to the processor by itself. Wi-Fi stays at full speed during a game (no power saving or background scans), and the video chip is no longer reset after a lost picture.
- **Lighter video on iPhone and iPad.** Decoded pictures go straight to the screen instead of being copied through memory.
- **Quit a game with the controller.** On a phone, tablet or TV, hold **View + Menu** (**Select + Start** on other controllers) for **4 seconds** to end the GeForce NOW session.
- **Your microphone on a TV, phone or tablet**: a headset or USB microphone plugged into the device is used for voice chat when the Microphone setting is on.
- **No more Switch names on phones, tablets and TVs**: the setting is now **Swap A/B and X/Y**, and help screens name your controller's buttons. The stats overlay no longer shows a battery level on a TV.

**The application identifies this release as 0.2.7 on every device, Switch and Switch 2 included.**

> **Have fun!**

## What's new in v0.2g

**NxNow arrives on Android phones, tablets and Google TV**, and the iPhone and iPad version gets much smoother. **Nothing changes on Switch and Switch 2**: the v0.2g release includes their v0.2f files unchanged.

- **NxNow on Android and Google TV.** One file, **`NxNow-Android.apk`**, for phones, tablets, Google TV and Android TV (Android 7.0 or later), with the same on-screen controller as on iPhone. On a TV, the remote moves through the menus and a Bluetooth controller plays. See [Android and Google TV](#android-and-google-tv).
- **Smoother video on iPhone and iPad.** The device's video chip now decodes the stream.
- **Choose your video codec on iPhone and iPad.** **Settings › Video codec**: **AV1** (default), **H.265** or **H.264**. AV1 needs an iPhone 15 Pro or later, or an iPad with an M3 chip or newer; other devices switch to H.265 by themselves, and H.264 is the last resort.
- **No more frozen picture on sign-in pages**, **clean sound** without clicks, and **a normal volume** (a percentage, 100 % by default) on phones and tablets.
- **Clean picture edges.** The sides of the picture stay black instead of showing stretched pixels.
- **Mouse mode by default** on a phone or tablet without a controller, ready for launcher sign-in.
- **View and Menu are separate buttons** on the on-screen controller: move, resize or hide each one on its own. **A quick tap on View now reaches the game**, for example to open Diablo's map.

**The iPhone, iPad and Android versions identify this release as 0.2.6.** The Switch NROs remain 0.2.5 (v0.2f).

> **Have fun!**

## What's new in v0.2f

**New platforms: Nintendo Switch 2, iPhone and iPad, with Android coming next**, plus **microphone support**.

- **NxNow now runs on Nintendo Switch 2.** Download **`NxNow-Switch2.nro`** for a Switch 2. **`NxNow.nro`** remains the version for Switch, Switch OLED and Switch Lite. See [Nintendo Switch 2](#nintendo-switch-2) for installation and differences.
- **NxNow on iPhone and iPad, with a virtual gamepad.** The phone and tablet version adds an on-screen controller: **play GeForce NOW games without a controller, using only your touchscreen**, in addition to the Switch version! A Bluetooth or USB controller works too: the on-screen one steps aside while it is connected. See [iPhone and iPad](#iphone-and-ipad) and [On a touchscreen](#on-a-touchscreen).
- **Android is next.** The Android version, with the same on-screen controller, is coming in a next update.
- **A touch controller you can make your own.** Xbox layout with two sticks, D-pad, A B X Y, bumpers, triggers, View and Menu. Hold the small controller button at the top of the screen to move, resize or hide each control. Size, opacity and the buttons at the top are also in **Settings › Advanced options**.
- **Sign in to launchers by touch.** The **Mouse** and **Touch** buttons at the top of the screen turn your finger into the mouse, for the EA app, Battle.net and other launchers, and **ABC** opens your phone's keyboard to type.
- **Talk in your games with a microphone.** On Switch, connect a headset with a microphone to the console; on a phone or tablet, its own microphone or headset is used. Then set **Settings › Advanced options › Controls & audio › Microphone** to **Enabled**. Your voice is sent to the game from the next launch. See [Microphone](#microphone).
- **The microphone is off by default.** Nothing is captured until you turn it on, and only while a game is streaming. Every version includes it.

All the improvements from v0.2e are included. **The application and hbmenu identify this release as 0.2.5.**

> **Have fun!**

## What's new in v0.2e

A small visual update with a **new logo for the application** and a clearer launch screen.

- **New NxNow V3 app icon.** Used in hbmenu, at startup, during loading and as the temporary image placeholder. The GitHub page now uses the same logo.
- **Consistent cloud branding.** The cloud-only **NxNow Externe** logo appears in the app headers, including game details, game launch, sign-in and stream status. **NxNow is written in white** beside the logo in the menu, details, launch and stream-status headers.
- **A more compact menu logo.** Its 54 × 54 size matches the navigation buttons.
- **Long game titles stay in their space.** Launch titles use at most two lines, with a smaller font when needed and an ellipsis for exceptionally long names, keeping the instructions and cancel button clear.
- **New screenshots from a real Switch.** See the updated library, game launch, in-game chat, performance HUD, language selection and settings below.

All the keyboard and streaming improvements from v0.2d are included. **The application and hbmenu identify this release as 0.2.4.**

## What's new in v0.2d

This update fixes the problems reported by players after v0.2c. **Thank you all for your valuable feedback and your precious help!**

- **Battle.net sign-in works with the on-screen keyboard.** In Mouse & Keyboard Mode, **ZR + R3** now opens a plain keyboard. It no longer submits the empty email or password form on its own. See the [FAQ](FAQ.md) for the step-by-step sign-in guide.
- **No more "controller disconnected" messages when typing.** Opening or closing the keyboard no longer makes games think the controller was unplugged. This removes Diablo IV's *"Please reconnect your controller"* and World of Warcraft's *Xbox 360 Controller / Input controller #1 connected/disconnected* chat messages.
- **ZR + R3 also closes the keyboard.** Press the same shortcut again to close it. What you have already typed stays in the text field.
- **Sharp pictures for games added from the catalog.** Their library background is now loaded in high definition, and their vertical cover fills the whole card in the library.
- **Catalog and Library buttons** at the top of the screen no longer touch each other.

> **Have fun, everyone!**

## What's new in v0.2c

- **Even more stable streaming, especially in demanding games such as Counter-Strike 2.** NxNow now absorbs the large bursts of data that heavy scenes send at once, instead of losing part of them over Wi-Fi.
- **Much better 60 FPS.** Pictures are no longer skipped in pairs when they arrive slightly bunched up, which removes the judder and the apparent FPS drops at 60 FPS.
- **Smarter recovery from lost packets.** When a packet goes missing, NxNow waits just long enough for GeForce NOW to resend it (based on your measured connection delay) instead of freezing the picture. There is no extra delay when nothing is lost.
- **New *Diagnostics* option** in Settings › Controls & audio, to save a detailed stream log when reporting a problem.

> **Recommended settings:** a maximum bitrate of **20 Mbps** gives the best balance of image quality and stability, at 30 or 60 FPS. On Wi-Fi, stay close to your router and prefer 5 GHz.

## What's new in v0.2b

- **Most popular games.** The catalog has a new *Most popular games* view, ranked by GeForce NOW's own popularity ranking (sign-in required). Also available from the main menu.
- **Add or remove games from your library.** The page of any game in your library now offers *Remove from my library*, next to *I own this game* in the catalog. Games you added in NxNow are deleted; games from your GeForce NOW account are hidden in NxNow and can be added back from the catalog at any time.
- **Fully working on-screen keyboard.** Every character, including digits, symbols and accents, now arrives exactly as typed in chats and text fields. NxNow automatically follows your console's keyboard layout (AZERTY, QWERTY, QWERTZ…) and sets the cloud PC to match.
- **Smoother audio and video streams.** Improved handling of the audio and video streams: the picture now catches up instantly after a network or decoding hiccup, so fast-paced games such as Counter-Strike 2 stay responsive.
- **Faster catalog browsing.** Game thumbnails you have already seen show up instantly, using a small, strictly limited amount of memory.
- **Purple and white paging buttons** that match the NxNow look.

> If the stream still stutters and the sound crackles, check your Wi-Fi first: get closer to your router and prefer 5 GHz.

---

## Meet NxNow

**NxNow brings your GeForce NOW gaming experience to Nintendo Switch.** Play compatible PC games from your connected library through an unofficial homebrew client, with an interface carefully designed for the console.

I wanted NxNow to feel like more than a streaming launcher. That's why I've put particular care into the details: a distinctive purple visual identity, smooth controller-friendly navigation, rich game artwork, useful in-game controls, and thoughtful touches throughout the experience. **My goal is simple: give you a cloud gaming experience that feels unique, intuitive, and genuinely enjoyable to use.**

Whether you're exploring your library, launching a game, waiting for a server, or playing, I hope the design and attention to detail will make you smile.

## Why you'll love it

- **Designed for Switch.** A native, purple-themed interface tailored to the console's 720p display, with rich game covers and a clean layout.
- **Multilingual by design.** Console-language-aware UI, including French translation, with localized game descriptions when available from GeForce NOW.
- **Your games in one place.** Browse your GeForce NOW library and catalog, search for titles, organize favorites, and select supported storefronts or launchers.
- **A more personal experience.** Discover free-to-play titles, explore game details, and fine-tune your streaming profile, audio, server, and controls.
- **Made for real gameplay.** Gamepad support, a controller-based mouse and keyboard mode, an on-screen keyboard you can move and resize, and USB keyboard/mouse support where available.
- **Helpful little details.** A streamlined sign-in flow using a QR code, animated loading screens, a clear queue experience, and an optional in-game performance HUD.
- **Quick access.** Create a HOME menu shortcut for a game using the built-in shortcut feature, subject to its installation requirements (Switch, Switch OLED and Switch Lite).

**Compatible titles can include games launched through Steam, EA, Battle.net, and other GeForce NOW-supported services.** Game access still depends on your account, game ownership or entitlement, region, and GeForce NOW availability.

## Screenshots

Original captures from a Nintendo Switch, showing the new design and existing gameplay tools. These captures were taken on 0.2.3, before the final v0.2e header-logo and white-label adjustments.

<table>
<tr>
<td align="center"><img src="docs/screenshots/v0.2e/library-world-of-warcraft.jpg" alt="NxNow library with the new cloud logo and World of Warcraft selected" width="390" /><br /><strong>Your library and the new cloud logo</strong></td>
<td align="center"><img src="docs/screenshots/v0.2e/library-diablo-immortal.jpg" alt="Second library page with Diablo Immortal, favorites and paging controls" width="390" /><br /><strong>Browse games, favorites and library pages</strong></td>
</tr>
<tr>
<td align="center"><img src="docs/screenshots/v0.2e/game-details.jpg" alt="World of Warcraft details with Play, HOME shortcut and next-stream settings" width="390" /><br /><strong>Game details and your next streaming profile</strong></td>
<td align="center"><img src="docs/screenshots/v0.2e/launching-cloud-rig.jpg" alt="NxNow requesting a cloud rig with queue and connection progress" width="390" /><br /><strong>Follow the cloud-rig launch and connection</strong></td>
</tr>
<tr>
<td align="center"><img src="docs/screenshots/v0.2e/interface-languages.jpg" alt="NxNow interface-language selector on a Nintendo Switch" width="390" /><br /><strong>Choose the interface language</strong></td>
<td align="center"><img src="docs/screenshots/v0.2e/settings.jpg" alt="NxNow advanced settings for game language, remembered graphics, server location and button mapping" width="390" /><br /><strong>Adjust game preferences and controls</strong></td>
</tr>
</table>

### Type in games and keep an eye on performance

<img src="docs/screenshots/v0.2e/in-game-chat-performance.jpg" alt="World of Warcraft gameplay with hello world typed in chat and the NxNow FPS, bitrate, ping, battery and input-mode HUD" width="780" />

Type in a game's chat or text fields with NxNow's purple keyboard (the Switch keyboard until v0.2h, shown below). **ZR + R3** opens or closes it; **L3 + R3** switches between gamepad and mouse/keyboard modes. Press **− and + together** to show or hide the performance HUD with FPS, bitrate, ping, battery level and the current input mode.

<img src="docs/screenshots/05-virtual-keyboard.jpg" alt="The Switch virtual keyboard open over an EA sign-in text field" width="780" />

The same keyboard can be used in supported launcher sign-in fields. In mouse/keyboard mode, select the field with the left stick and ZR, then open the keyboard with **ZR + R3**. See the [FAQ & Tips](FAQ.md) for the complete guide.

### From the library to gameplay

<img src="docs/screenshots/v0.2e/world-of-warcraft-loading.jpg" alt="World of Warcraft Forever retrieving server information while streamed to Nintendo Switch" width="780" />

### Performance settings and languages

Choose your streaming profile in **Settings** or from a game's **Next stream** panel. Advanced options let you adjust resolution, frame rate, bitrate, codec and server location. Settings are saved automatically and apply to your next game session.

The interface supports **English, Simplified Chinese, Spanish, Russian, Italian, French, Polish and Ukrainian**, plus automatic selection from your console language. The separate **Game language** preference can follow NxNow or request another supported language; availability depends on the game and GeForce NOW.

## Get started

1. Download **`NxNow.nro`** or the SD package from the [latest Releases](https://github.com/kazar-root/NxNow/releases).
2. Copy `NxNow.nro` to `sdmc:/switch/NXNow/NxNow.nro`.
3. Launch **hbmenu in application mode** (hold **R** while launching an installed game), then open NxNow. Application mode provides the memory needed for streaming.
4. Connect your Switch to the internet. Select the profile icon in NxNow and scan the QR code using your phone to sign in to NVIDIA.
5. Explore your library or the GeForce NOW catalog, select the appropriate storefront for games you own, and start playing.

NxNow keeps its account-related local data and settings in `sdmc:/switch/NXNow/`. To update, replace the NRO while preserving that folder.

### Nintendo Switch 2

NxNow has a separate Switch 2 build. It needs a Switch 2 homebrew environment that runs Switch 2 NROs in application mode, such as KaiHEN title takeover with the Homebrew Menu.

1. Download **`NxNow-Switch2.nro`** (not `NxNow.nro`, which is for Switch, Switch OLED and Switch Lite).
2. Copy it to `sdmc:/switch/NXNow/NxNow.nro`. Keep only one NxNow NRO in that folder.
3. Start NxNow from the Homebrew Menu and sign in as above.

Differences from the Switch version:

- Video is decoded by the console's CPU and drawn with Vulkan. The **Quality** profile streams in 1080p at 60 FPS.
- The interface follows the console's display: 1080p in handheld mode, and the TV output when docked.
- HOME Menu shortcuts are not available: installing them needs Atmosphère's signature patches.

### iPhone and iPad

NxNow for iPhone and iPad (iOS 15 or later) is distributed as an unsigned **`NxNow-iOS.ipa`**, outside the App Store.

1. Download **`NxNow-iOS.ipa`** from the [latest Releases](https://github.com/kazar-root/NxNow/releases).
2. Install it with a sideloading tool that signs apps with your own Apple ID, such as **AltStore** or **Sideloadly**.
3. Open NxNow and sign in to NVIDIA as on the Switch.

With a free Apple ID, apps installed this way must be refreshed every 7 days.

### Android and Google TV

NxNow for Android (7.0 or later) is distributed as **`NxNow-Android.apk`**, outside the Play Store. The same file works on phones, tablets, Google TV and Android TV, in 64-bit and 32-bit.

1. Download **`NxNow-Android.apk`** from the [latest Releases](https://github.com/kazar-root/NxNow/releases). On a TV, copy it with a USB drive and a file manager, or with an app such as *Send Files to TV* or *Downloader*.
2. Open it and allow that app to install unknown apps when Android asks. If Play Protect warns you, choose **Install anyway**.
3. Open NxNow and sign in to NVIDIA as on the Switch.

On a TV, NxNow appears on the home screen with its banner. The remote moves through the menus and **Back** goes back; play with a Bluetooth controller. **RT + R3** opens NxNow's purple keyboard to type in a game, and holding **View + Menu** (**Select + Start**) for 4 seconds ends the session. The on-screen controller and the **Screen notch** option are not shown on a TV. An Ethernet cable gives the steadiest picture; on Wi-Fi, the quality of your network decides how many packets are lost.

Updates install over the previous version and keep your account and settings.

### On a touchscreen

On iPhone, iPad and Android phones and tablets, the on-screen controller appears once the game is on screen, and steps aside while a controller is connected. Without a controller, a game starts in **Mouse** mode, for launcher sign-in. View and Menu are separate controls: move, resize or hide each one on its own.

| On screen | Action |
| --- | --- |
| **Controller button** (top) | Show or hide the on-screen controller |
| **Hold the controller button** | Move, resize or hide each control |
| **ABC** | Open or close the purple keyboard |
| **Mouse** | The left stick moves the pointer, **RT / LT** click, and a tap on the game clicks where you touch. Tap again for the controller |
| **Touch** | The controller hides and the whole screen clicks where you touch, for launchers and sign-in screens. Tap again for the controller |
| **Hold View + Menu** | Leave the game |

**Settings › Advanced options** also has the controller's size and opacity, the purple keyboard's size and opacity, the keyboard button, and **Screen notch**: **Avoid it** keeps the app and the game clear of the notch, **Full screen** uses the whole screen.

### Microphone

1. On Switch, connect a headset with a microphone to the console: to the headphone jack, or a USB headset. On a phone or tablet, its own microphone or a plugged-in headset is used; on a TV, plug in a USB or Bluetooth headset or microphone.
2. In NxNow, open **Settings › Advanced options › Controls & audio**, set **Microphone** to **Enabled**, then save. On a phone, tablet or TV, allow NxNow to use the microphone when asked.
3. Launch your game. In its voice-chat options, choose the default microphone.

Voice chat works in games that support it. If the headset is connected after the game starts, NxNow detects it within a few seconds.

By default, NxNow follows your console language for its interface and requests the same language from GeForce NOW when launching a game. A manual language choice takes priority; the game must support the requested language and may retain its own language settings.

### In-game shortcuts

| Controls | Action |
| --- | --- |
| **L3 + R3** | Switch between gamepad and mouse/keyboard modes |
| **ZR + R3** | Open or close the purple keyboard |
| **− and +** | Show or hide the streaming performance HUD |
| **Left stick** (mouse mode) | Move the pointer |
| **ZR / ZL** (mouse mode) | Left / right click |
| **D-pad** (mouse mode) | Keyboard arrow keys |
| **−** (mouse mode) | Escape |

With a controller on iPhone, iPad, Android or a TV, the same shortcuts use your controller's names: **RT + R3** opens the keyboard, **View + Menu** shows the HUD, **hold View + Menu** for 4 seconds (**Select + Start** on other controllers) leaves the game, and **RT / LT** click in mouse mode.

### The purple keyboard

| Switch | Other controllers | Action |
| --- | --- | --- |
| **D-pad** or **left stick** | **D-pad** or **left stick** | Move between keys |
| **A** / **B** | **A** / **B** | Type / delete |
| **X** / **Y** | **X** / **Y** | Space / capitals |
| **L3** | **L3** | Symbols (@#&) |
| **+** / **−** | **Menu** / **View** | Send Enter / close |
| **L / R** | **LB / RB** | Opacity |
| **ZL / ZR** | **LT / RT** | Size |

On a touchscreen, and on the Switch in handheld mode, tap the keys. Hold the line of text or the keyboard's edge for 3 seconds, then drag, to move it.

ℹ️ Questions about sign-in, keyboards, 60 FPS or connection tips? See the **[FAQ & Tips](FAQ.md)**.

## A project made with passion

NxNow is an independent community project, created by **[KazaR-RooT](https://github.com/kazar-root)**. This is an early release, and your feedback can help make it even better. If you enjoy the app, consider leaving a ⭐ on GitHub or sharing your experience!

Found a bug or have a suggestion? [Open an issue](https://github.com/kazar-root/NxNow/issues). Please include your NxNow version, game, storefront, and steps to reproduce, but never share passwords, access tokens, session files, or console keys.

## Another project: LunaNX 🌙

If you like NxNow, you might also enjoy **[LunaNX](https://github.com/kazar-root/LunaNX)** — my other Nintendo Switch cloud gaming homebrew project, focused on **Amazon Luna**.

**Two different cloud gaming experiences, one shared ambition:** bringing more of the games you love to Nintendo Switch, with interfaces designed specifically for the console.

[**Explore LunaNX on GitHub**](https://github.com/kazar-root/LunaNX)

---

## Acknowledgements & credits

A very special thank-you to **[Blade-Punisher and SwitchNOW](https://github.com/Blade-Punisher/SwitchNOW)**. Without that project, I might never have been inspired to build NxNow.

Thank you to **[XITRIX](https://github.com/XITRIX)**, whose Moonlight-Switch and Borealis work brought Switch 2 support (Vulkan rendering, SDL3 window, Switch 2 input), and to **Zak Thompson**, whose Switch 2 port of LunaNX is the basis of the NxNow Switch 2 build.

My thanks also go to the developers of **OpenNOW / OpenCloudGaming** and the open-source communities and maintainers behind **devkitPro, libnx, Deko3D, Borealis, SDL, FFmpeg, and libpeer**. Their work and contributions make projects like this possible. All applicable original authorship and copyright notices must be preserved.

And of course, thank you to everyone who tests NxNow, shares feedback, reports bugs, and helps the project grow.

**— KazaR-RooT**

## Licenses & legal notices

NxNow is an **unofficial, independent homebrew application**. It is not affiliated with, endorsed by, or supported by **NVIDIA** or **Nintendo**. GeForce NOW, NVIDIA, Nintendo Switch, and all game titles, logos, and artwork are trademarks or property of their respective owners.

NxNow **does not include or grant games, game licenses, or GeForce NOW subscriptions**. A valid NVIDIA account and applicable service access, game entitlements, storefront accounts, and regional availability are required. Service behavior, queue times, and supported titles may change.

The application's MIT-licensed source code retains the [repository's MIT license](LICENSE), including the original copyright notices and notices for NxNow modifications. The iPhone, iPad and Android versions include the touch controller of my LunaONE project (`app/src/input/touch_gamepad.*`, `touch_pad_paint.hpp`), licensed under GPL-3.0-only: **those versions are distributed under GPL-3.0**. Third-party components remain subject to their respective licenses. The bundled FFmpeg build uses `--enable-gpl`; distribution of the combined NRO is subject to the corresponding GPL obligations. **Do not remove original third-party notices or assume the MIT license alone covers every distributed binary.**

Before redistribution, consult [NOTICE.md](NOTICE.md), the [third-party licenses](licenses/), [dependency documentation](docs/DEPENDENCIES.md), and any separate notices for the HOME shortcut installer at `tools/nxnow-forwarder-installer/`. Building the iPhone, iPad and Android versions is described in [docs/MOBILE.md](docs/MOBILE.md).
