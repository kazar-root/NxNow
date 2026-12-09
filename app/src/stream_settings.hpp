#pragma once

#include <string>
#include <vector>

namespace nxnow
{

struct StreamSettings
{
    std::string preset_id = "balanced";
    std::string label     = "Balanced";
    int width             = 1280;
    int height            = 720;
    int fps               = 60;
    int bitrate_kbps      = 12000;
#if defined(PLATFORM_IOS)
    // AV1, H265 or H264: the device falls back to the next one it decodes
    // with its video chip (see video_codec_choice.hpp).
    std::string codec     = "AV1";
#else
    std::string codec     = "H264";
#endif
    std::string region    = "Auto";
    bool audio_enabled    = true;
#if defined(NXNOW_MOBILE)
    // Percent of the decoded level: phones decode Opus at full scale.
    int audio_volume      = 100;
#else
    int audio_volume      = 1200;
#endif
    int audio_buffer_ms   = 60;
    // Off by default: the voice is sent only when the player turns it on.
    bool microphone_enabled = false;
    std::string video_backend = "Auto";
    bool debug_diagnostics = false;
    bool stats_overlay_enabled = false;
    std::string game_language = "Auto";
    bool persist_game_settings = true;
    std::string controller_layout = "Switch";
    std::string stream_mode = "Optimal";
    std::string image_quality_mode = "Adaptive";
    std::string interface_language = "auto";
    bool community_proxy_enabled = false;
    std::string community_proxy_url;
    int queue_notify_threshold = 10;
    int mouse_speed_percent = 100;
    // Runtime launch snapshot, always derived from console keyboard settings.
    std::string keyboard_layout = "auto";
    // iPhone, iPad and Android: the on-screen controller, as its editor
    // leaves it (size and opacities in percent, places of its parts). Off,
    // nothing of it shows. The virtual keyboard is LunaONE's purple one
    // (size and opacity in percent); its « ABC » button sits beside the
    // controller's show/hide button.
    bool touch_controls = true;
    bool virtual_keyboard = true;
    bool keyboard_button = true;
    // Phones with a notch: the interface and the game stay inside the safe
    // area (a slightly smaller picture). Off: the whole screen.
    bool avoid_notch = true;
    int touch_size = 100;
    int touch_opacity = 60;
    int touch_toggle_opacity = 60;
    int keyboard_button_opacity = 60;
    int virtual_keyboard_size = 100;
    int virtual_keyboard_opacity = 100;
    // Where a long press put the purple keyboard, in % of the room around it:
    // 0 left to 100 right, 0 top to 100 bottom.
    int virtual_keyboard_x = 50;
    int virtual_keyboard_y = 100;
    std::string touch_layout;

    bool operator==(const StreamSettings&) const = default;
};

struct GameLanguageOption
{
    std::string code;
    std::string label;
};

const std::vector<StreamSettings>& StreamPresets();
const std::vector<GameLanguageOption>& GameLanguageOptions();
std::string GameLanguageLabel(const std::string& code);
StreamSettings LoadStreamSettings();
bool SaveStreamSettings(const StreamSettings& settings);
StreamSettings NextStreamPreset(const StreamSettings& current);
std::string FormatStreamSettings(const StreamSettings& settings);

} // namespace nxnow
