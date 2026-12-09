#include "settings_tab.hpp"
#include "app_state.hpp"
#include "localization.hpp"
#include "membership_tier_policy.hpp"
#include "controls_help_view.hpp"
#include "ui_helpers.hpp"
#if defined(NXNOW_MOBILE)
#include "platform/mobile_platform.hpp"
#endif

namespace nxnow
{
void SettingsTab::BuildAccountPage()
{
    const auto& state = AppState::Instance();
    auto* account = MakeSection({});
    if (state.HasSession())
    {
        const auto& user = state.session()->user;
        AddInfoLine(account, "User", user.display_name);
        AddInfoLine(account, "Membership", user.membership_tier_verified ? Tr(user.membership_tier) : Tr("Unknown"));
        account->addView(MakeActionRow("Sign out", "Disconnect this account from this console.",
            state.session()->user.display_name,
            [this](brls::View* view) { return ClearSavedLogin(view); }, true));
    }
    else
        account->addView(MakeActionRow("Sign in to GeForce NOW", "Sign in securely using your phone.", "Connect",
            [this](brls::View* view) { return BeginLogin(view); }));
    content_container_->addView(account);
}

void SettingsTab::BuildStreamPage()
{
    auto* stream = MakeSection({});
    stream->addView(MakeOptionRow("Streaming profile",
        "A preset sets resolution, FPS and bitrate together. Custom lets you adjust each value.",
        [this] { return draft_settings_.label; },
        [this](brls::View* view) { return ChooseQualityPreset(view); }));
    if (draft_settings_.preset_id == "custom")
    {
        stream->addView(MakeOptionRow("Resolution", "Applied when a new stream starts.",
            [this] { return std::to_string(draft_settings_.width) + " x " + std::to_string(draft_settings_.height); },
            [this](brls::View* view) { return CycleResolution(view); }));
        stream->addView(MakeOptionRow("Frame rate", "Maximum stream frame rate. Applied to the next game launch.",
            [this] { return std::to_string(draft_settings_.fps) + " FPS"; },
            [this](brls::View* view) { return CycleFrameRate(view); }));
        stream->addView(MakeOptionRow("Maximum bitrate", "Maximum network bitrate, not a constant target. Applied to the next game launch.",
            [this] { return BitrateValue(draft_settings_.bitrate_kbps); },
            [this](brls::View* view) { return CycleBitrate(view); }));
    }
#if defined(PLATFORM_IOS)
    stream->addView(MakeOptionRow("Video codec",
        "AV1 gives the best picture for the same bitrate but needs an iPhone 15 Pro, an iPad or Mac with an M3 chip, or newer: other devices use H.265. H.264 is the last resort. The video chip decodes all three. Applied to the next game launch.",
        [this] {
            const auto wanted = video::ParseVideoCodec(draft_settings_.codec);
            const auto used = video::ResolveVideoCodec(wanted, mobile::DecodesInHardware);
            std::string label = video::VideoCodecLabel(wanted);
            if (used != wanted)
                label += std::string(" → ") + video::VideoCodecLabel(used);
            return label;
        },
        [this](brls::View*) {
            draft_settings_.codec = video::VideoCodecName(
                video::NextVideoCodec(video::ParseVideoCodec(draft_settings_.codec)));
            MarkDirty();
            return true;
        }));
#endif
    content_container_->addView(stream);
}

void SettingsTab::BuildPreferencesPage()
{
    auto* controls = MakeSection("Controls & audio");
#if defined(NXNOW_MOBILE)
    // "Switch" keeps each letter on its button; "Xbox" swaps A/B and X/Y.
    controls->addView(MakeOptionRow("Swap A/B and X/Y",
        "Swaps the A and B buttons, and X and Y, of a controller in hand. The touch controller keeps its letters.",
        [this] { return draft_settings_.controller_layout == "Xbox" ? "Enabled" : "Disabled"; },
        [this](brls::View* view) { return ToggleControllerLayout(view); }));
#else
    controls->addView(MakeOptionRow("Button mapping",
        "Current mapping uses Xbox positions (A/B and X/Y swapped). Switch mapping matches the letters: A=A, B=B, X=X, Y=Y. L=LB, R=RB, ZL=LT, ZR=RT in both modes.",
        [this] { return draft_settings_.controller_layout == "Switch" ? "Switch mapping" : "Xbox mapping"; },
        [this](brls::View* view) { return ToggleControllerLayout(view); }));
#endif
    controls->addView(MakeOptionRow("Mouse speed",
        "Adjust left-stick mouse speed. L3 + R3 switches between mouse and gamepad in every game.",
        [this] { return std::to_string(draft_settings_.mouse_speed_percent) + " %"; },
        [this](brls::View* view) { return ChooseMouseSpeed(view); }));
    controls->addView(MakeOptionRow("Audio output", "Enable or mute GeForce NOW audio.",
        [this] { return draft_settings_.audio_enabled ? "Enabled" : "Muted"; },
        [this](brls::View* view) { return ToggleAudio(view); }));
    controls->addView(MakeOptionRow("Volume", "Adjust stream audio volume.",
#if defined(NXNOW_MOBILE)
        [this] { return std::to_string(draft_settings_.audio_volume) + " %"; },
#else
        [this] { return std::to_string(draft_settings_.audio_volume / 100) + "x"; },
#endif
        [this](brls::View* view) { return CycleAudioVolume(view); }));
    controls->addView(MakeOptionRow("Microphone",
#if defined(NXNOW_MOBILE)
        "Send your voice to the game with the microphone of your phone or tablet, or a headset or microphone plugged in (USB or Bluetooth), on a TV too. Plugged in during a game, it is picked up within a few seconds. Applied to the next game launch.",
#else
        "Send your voice to the game with a USB headset or a headset plugged into the console. Applied to the next game launch.",
#endif
        [this] { return draft_settings_.microphone_enabled ? "Enabled" : "Disabled"; },
        [this](brls::View* view) { return ToggleMicrophone(view); }));
    controls->addView(MakeOptionRow("Stream stats overlay",
#if defined(NXNOW_MOBILE)
        "Show FPS, bitrate, latency and battery level. Press View + Menu during play to toggle these stats.",
#else
        "Show FPS, bitrate, latency and battery level. Press Plus + Minus during play to toggle these stats.",
#endif
        [this] { return draft_settings_.stats_overlay_enabled ? "Enabled" : "Disabled"; },
        [this](brls::View* view) { return ToggleStatsOverlay(view); }));
    controls->addView(MakeOptionRow("Diagnostics",
        "Writes detailed stream logs to sdmc:/switch/NXNow/stream_trace.log to investigate lag, freezes or packet loss. Leave disabled for normal play.",
        [this] { return draft_settings_.debug_diagnostics ? "Enabled" : "Disabled"; },
        [this](brls::View* view) { return ToggleDiagnostics(view); }));
    content_container_->addView(controls);
#if defined(NXNOW_MOBILE)
    BuildTouchSections();
#else
    // The purple keyboard (R3 + ZR in a game).
    auto* keyboard = MakeSection("Virtual keyboard");
    keyboard->addView(MakeOptionRow("Keyboard size",
        "The size of the purple keyboard over the game. Smaller, more of the game shows above it.",
        [this] { return std::to_string(draft_settings_.virtual_keyboard_size) + " %"; },
        [this](brls::View*) {
            return ChoosePercent("Keyboard size", {40, 50, 60, 70, 80, 90, 100},
                                 &StreamSettings::virtual_keyboard_size);
        }));
    keyboard->addView(MakeOptionRow("Keyboard opacity",
        "How much of the game shows through the purple keyboard. The keys' letters stay readable.",
        [this] { return std::to_string(draft_settings_.virtual_keyboard_opacity) + " %"; },
        [this](brls::View*) {
            return ChoosePercent("Keyboard opacity", {20, 30, 40, 50, 60, 70, 80, 90, 100},
                                 &StreamSettings::virtual_keyboard_opacity);
        }));
    content_container_->addView(keyboard);
#endif
}

#if defined(NXNOW_MOBILE)
void SettingsTab::BuildTouchSections()
{
    // A TV has neither a notch nor a touchscreen; its keyboard stays (ZR + R3).
    const bool television = mobile::IsTelevision();
    if (!television) {
    auto* screen = MakeSection("Screen");
    screen->addView(MakeOptionRow("Screen notch",
        "Avoid it: the interface and the game stay clear of the notch and the rounded corners, in a slightly smaller picture. Full screen: the whole screen, the notch may hide the sides.",
        [this] { return draft_settings_.avoid_notch ? "Avoid it" : "Full screen"; },
        [this](brls::View*) { return ToggleOption(&StreamSettings::avoid_notch); }));
    content_container_->addView(screen);

    // The same choices as LunaONE's touch controller and virtual keyboard.
    auto* touch = MakeSection("Touch controller");
    touch->addView(MakeOptionRow("Touch controller",
        "Shows a controller on screen during a game, to play with the touchscreen alone. It hides while a controller is connected. In a game, hold its button at the top of the screen to move, resize or hide the controls.",
        [this] { return draft_settings_.touch_controls ? "Enabled" : "Disabled"; },
        [this](brls::View*) { return ToggleOption(&StreamSettings::touch_controls); }));
    touch->addView(MakeOptionRow("Touch controller opacity", "How visible the controls are over the game.",
        [this] { return std::to_string(draft_settings_.touch_opacity) + " %"; },
        [this](brls::View*) {
            return ChoosePercent("Touch controller opacity", {5, 10, 20, 40, 60, 80, 100}, &StreamSettings::touch_opacity);
        }));
    touch->addView(MakeOptionRow("Touch controller size",
        "The size of the whole controller. Each control can also be resized in the game.",
        [this] { return std::to_string(draft_settings_.touch_size) + " %"; },
        [this](brls::View*) {
            return ChoosePercent("Touch controller size", {20, 30, 40, 50, 60, 70, 80, 90, 100, 120, 140},
                                 &StreamSettings::touch_size);
        }));
    touch->addView(MakeOptionRow("Touch controller layout",
        "Custom: the places, sizes and hidden controls chosen in a game. Default brings back the usual layout.",
        [this] { return draft_settings_.touch_layout.empty() ? "Default" : "Customized"; },
        [this](brls::View* view) { return ChooseTouchLayout(view); }));
    touch->addView(MakeOptionRow("Controller button opacity",
        "The button at the top of the screen that shows or hides the touch controller. At 0 % it is out of sight but still answers a finger.",
        [this] { return std::to_string(draft_settings_.touch_toggle_opacity) + " %"; },
        [this](brls::View*) {
            return ChoosePercent("Controller button opacity", {0, 5, 10, 20, 40, 60, 80, 100},
                                 &StreamSettings::touch_toggle_opacity);
        }));
    content_container_->addView(touch);
    }

    auto* keyboard = MakeSection("Virtual keyboard");
    keyboard->addView(MakeOptionRow("Virtual keyboard",
        "The purple keyboard, to type in games with a controller or your fingers. The ABC button of the touch controller opens it, and so does RT + R3. Hold its line of text or its edge for 3 seconds to move it.",
        [this] { return draft_settings_.virtual_keyboard ? "Enabled" : "Disabled"; },
        [this](brls::View*) { return ToggleOption(&StreamSettings::virtual_keyboard); }));
    keyboard->addView(MakeOptionRow("Keyboard button",
        "The ABC button beside the controller button. Hidden, RT + R3 still opens the keyboard.",
        [this] { return draft_settings_.keyboard_button ? "Shown" : "Hidden"; },
        [this](brls::View*) { return ToggleOption(&StreamSettings::keyboard_button); }));
    keyboard->addView(MakeOptionRow("Keyboard size",
        "The size of the purple keyboard over the game. Smaller, more of the game shows above it.",
        [this] { return std::to_string(draft_settings_.virtual_keyboard_size) + " %"; },
        [this](brls::View*) {
            return ChoosePercent("Keyboard size", {40, 50, 60, 70, 80, 90, 100},
                                 &StreamSettings::virtual_keyboard_size);
        }));
    keyboard->addView(MakeOptionRow("Keyboard opacity",
        "How much of the game shows through the purple keyboard. The keys' letters stay readable.",
        [this] { return std::to_string(draft_settings_.virtual_keyboard_opacity) + " %"; },
        [this](brls::View*) {
            return ChoosePercent("Keyboard opacity", {20, 30, 40, 50, 60, 70, 80, 90, 100},
                                 &StreamSettings::virtual_keyboard_opacity);
        }));
    content_container_->addView(keyboard);
}
#endif

void SettingsTab::BuildAppPage()
{
    auto* language = MakeSection({});
    language->addView(MakeOptionRow("App language", "Choose the launcher language.",
        [this] { return InterfaceLanguageLabel(draft_settings_.interface_language); },
        [this](brls::View* view) { return ChooseInterfaceLanguage(view); }));
    content_container_->addView(language);
    auto* about = MakeSection({});
    about->addView(MakeActionRow("Controls & help", "Controller shortcuts and automatic USB keyboard/mouse support in every game.", "Open",
        [](brls::View*) {
            brls::Application::pushActivity(new brls::Activity(new ControlsHelpView()));
            return true;
        }));
    about->addView(MakeActionRow("Check for updates", "Check the latest NxNow release on GitHub.", "GitHub",
        [this](brls::View* view) { return CheckForUpdates(view); }));
    content_container_->addView(about);
}

void SettingsTab::BuildAdvancedPage()
{
    auto* language = MakeSection("Game preferences");
    language->addView(MakeOptionRow("Game language", "Same as NxNow follows the app language. An explicit language/country overrides it for supported games.",
        [this] { return GameLanguageLabel(draft_settings_.game_language); },
        [this](brls::View* view) { return ChooseGameLanguage(view); }));
    language->addView(MakeOptionRow("Remember game graphics",
        "Ask GeForce NOW to keep supported in-game settings between sessions.",
        [this] { return draft_settings_.persist_game_settings ? "Enabled" : "Disabled"; },
        [this](brls::View* view) { return TogglePersistGameSettings(view); }));
    content_container_->addView(language);
    language->addView(MakeOptionRow("Server location",
        "Choose an advertised GeForce NOW server region. This does not change the game's language or your account country.",
        [this] { return ServerLocationValue(); },
        [this](brls::View* view) { return ChooseServerLocation(view); }));
}
}
