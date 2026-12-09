#pragma once

#include "network_utils.hpp"
#include "stream/video_codec_choice.hpp"

// iPhone, iPad and Android support. Only built when NXNOW_MOBILE is defined.

#include <string>
#include <string_view>

namespace nxnow::mobile
{

// Makes the app's private data folder the current directory. NxNow's data
// paths ("sdmc:/switch/NXNow/...") are then relative paths inside it, so the
// account, settings and logs keep the layout they have on the Switch.
bool EnterDataDirectory(std::string& error);

// Google TV or Android TV: no touchscreen, a remote and a Bluetooth
// controller. Main thread only (asks Android the first time).
bool IsTelevision();

// A file bundled with the app (the Switch's RomFS), e.g. "certs/x.pem".
// Empty when the file is missing. The data stays valid for the app's lifetime.
std::string_view BundledFile(const char* path);

// The system keyboard, for typing into a game: no autocorrection, no
// capitals added, Return sends the text. False when it cannot open.
bool StartTextInput();
void StopTextInput();
bool TextInputActive();
bool ScreenKeyboardShown();

// The part of the safe area (notch, rounded corners, home bar) the interface
// still covers, as insets in interface units, and how many of those units
// make a point (iOS) or a density-independent pixel (Android).
struct ScreenInsets
{
    float left = 0, top = 0, right = 0, bottom = 0;
    float units_per_point = 1;
    // A tablet: its points are larger, so the controls are capped smaller.
    bool tablet = false;
};
ScreenInsets ReadScreenInsets();

// A finger's position as SDL gives it (0 to 1 across the window), in
// interface units.
void FingerToInterface(float window_x, float window_y, float& x, float& y);

// The notch setting: true keeps the interface and the game inside the safe
// area (a slightly smaller picture, nothing under the notch); false uses the
// whole screen. Applied at once, and again when the safe area changes.
void SetAvoidNotch(bool avoid);

// Android: Wi-Fi without power saving or background scans while a game
// streams (main thread). Elsewhere it does nothing.
void SetStreamWifiLock(bool held);

// Whether the video chip decodes this codec (VideoToolbox on iPhone and
// iPad). AV1 needs an A17 Pro, an M3 or newer.
bool DecodesInHardware(video::VideoCodec codec);

// The network in use: Wi-Fi, mobile or Ethernet, with the signal's bars when
// the system gives them, and on iPhone the mobile generation ("5G", "4G")
// (ios_network.mm). Any thread; on iPhone and iPad the bars are read again
// from the main thread only.
NetworkConnectionInfo ReadNetworkConnection();

} // namespace nxnow::mobile
