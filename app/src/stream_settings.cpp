#include "stream_settings.hpp"
#include "app_paths.hpp"
#include "atomic_file_replace.hpp"
#include "localization.hpp"
#include "server_location_policy.hpp"
#include "stream_mode_policy.hpp"

#include <jansson.h>

#ifdef __SWITCH__
#include <sys/stat.h>
#endif

#include <cstdio>
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <limits>
#include <memory>

namespace nxnow
{
namespace
{

using JsonPtr = std::unique_ptr<json_t, decltype(&json_decref)>;

std::string GetAppHome()
{
    return AppHomePath();
}

std::string GetSettingsPath()
{
    return GetAppHome() + "/stream_settings.json";
}

void EnsureAppHome()
{
    PrepareAppStorage();
}

std::string ReadTextFile(const std::string& path)
{
    std::ifstream stream(path, std::ios::binary);
    if (!stream.is_open())
        return "";

    return std::string(
        std::istreambuf_iterator<char>(stream),
        std::istreambuf_iterator<char>());
}

std::string JsonString(json_t* value)
{
    if (!json_is_string(value))
        return "";

    const char* raw = json_string_value(value);
    return raw ? raw : "";
}

int JsonInt(json_t* object, const char* key, int fallback)
{
    if (!object || !json_is_object(object))
        return fallback;

    json_t* value = json_object_get(object, key);
    if (!json_is_integer(value))
        return fallback;

    const json_int_t integer = json_integer_value(value);
    if (integer < std::numeric_limits<int>::min() ||
        integer > std::numeric_limits<int>::max())
        return fallback;

    return static_cast<int>(integer);
}

bool JsonBool(json_t* object, const char* key, bool fallback)
{
    if (!object || !json_is_object(object))
        return fallback;
    json_t* value = json_object_get(object, key);
    return json_is_boolean(value) ? json_is_true(value) : fallback;
}

std::string JsonField(json_t* object, const char* key, const std::string& fallback)
{
    if (!object || !json_is_object(object))
        return fallback;

    const std::string value = JsonString(json_object_get(object, key));
    return value.empty() ? fallback : value;
}

StreamSettings Sanitize(StreamSettings settings)
{
    const StreamSettings defaults;
    if (settings.width <= 0)
        settings.width = defaults.width;
    if (settings.height <= 0)
        settings.height = defaults.height;
    if (settings.fps <= 0)
        settings.fps = defaults.fps;
    if (settings.bitrate_kbps <= 0)
        settings.bitrate_kbps = defaults.bitrate_kbps;

#if defined(PLATFORM_IOS)
    if (settings.codec != "AV1" && settings.codec != "H265" && settings.codec != "H264")
        settings.codec = defaults.codec;
#else
    if (settings.codec != "H264")
        settings.codec = "H264";
#endif

    if (server_location::IsAutomatic(settings.region))
        settings.region = "Auto";
    else
    {
        settings.region =
            server_location::NormalizeStreamingBaseUrl(settings.region);
        if (settings.region.empty())
            settings.region = "Auto";
    }

#if defined(NXNOW_MOBILE)
    settings.audio_volume = std::max(25, std::min(200, settings.audio_volume));
#else
    settings.audio_volume = std::max(800, std::min(1600, settings.audio_volume));
#endif
    settings.audio_buffer_ms = std::max(30, std::min(100, settings.audio_buffer_ms));
    if (settings.video_backend != "Auto" && settings.video_backend != "NVDEC" &&
        settings.video_backend != "Software")
        settings.video_backend = "Auto";

    const auto& languages = GameLanguageOptions();
    const bool language_supported = std::any_of(
        languages.begin(), languages.end(), [&settings](const GameLanguageOption& option) {
            return option.code == settings.game_language;
        });
    if (!language_supported)
        settings.game_language = "Auto";

    settings.mouse_speed_percent = std::clamp(settings.mouse_speed_percent, 25, 300);
    settings.touch_size = std::clamp(settings.touch_size, 20, 140);
    settings.touch_opacity = std::clamp(settings.touch_opacity, 5, 100);
    settings.touch_toggle_opacity = std::clamp(settings.touch_toggle_opacity, 0, 100);
    settings.keyboard_button_opacity = std::clamp(settings.keyboard_button_opacity, 0, 100);
    settings.virtual_keyboard_size = std::clamp(settings.virtual_keyboard_size, 40, 100);
    settings.virtual_keyboard_opacity = std::clamp(settings.virtual_keyboard_opacity, 20, 100);
    settings.virtual_keyboard_x = std::clamp(settings.virtual_keyboard_x, 0, 100);
    settings.virtual_keyboard_y = std::clamp(settings.virtual_keyboard_y, 0, 100);
    // The editor writes letters, digits and = , ; - only.
    if (settings.touch_layout.size() > 4096 ||
        !std::all_of(settings.touch_layout.begin(), settings.touch_layout.end(), [](char c) {
            return std::isalnum(static_cast<unsigned char>(c)) || c == '=' || c == ',' || c == ';' || c == '-';
        }))
        settings.touch_layout.clear();
    if (settings.controller_layout != "Xbox" && settings.controller_layout != "Switch")
        settings.controller_layout = "Switch";

    if (settings.stream_mode == "Pushed")
        settings.stream_mode = "Reinforced";
    if (settings.stream_mode != "Optimal" && settings.stream_mode != "Reinforced")
        settings.stream_mode = "Optimal";

    if (settings.image_quality_mode != "Original" &&
        settings.image_quality_mode != "Adaptive" &&
        settings.image_quality_mode != "Clarity")
        settings.image_quality_mode = "Adaptive";

    if (settings.queue_notify_threshold != 5 && settings.queue_notify_threshold != 10 &&
        settings.queue_notify_threshold != 20 && settings.queue_notify_threshold != 50)
        settings.queue_notify_threshold = 10;

    if (settings.interface_language != "auto" && !IsSupportedInterfaceLanguage(settings.interface_language))
        settings.interface_language = "auto";

    settings.community_proxy_enabled = false;
    settings.community_proxy_url.clear();

    return settings;
}

} // namespace

const std::vector<StreamSettings>& StreamPresets()
{
    const auto make_preset = [](
        const char* id, const char* label, int width, int height, int fps, int bitrate_kbps) {
        StreamSettings preset;
        preset.preset_id = id;
        preset.label = label;
        preset.width = width;
        preset.height = height;
        preset.fps = fps;
        preset.bitrate_kbps = bitrate_kbps;
        return preset;
    };
    static const std::vector<StreamSettings> presets = {
        make_preset("safe", "Safe", 1280, 720, 30, 8000),
        make_preset("balanced", "Balanced", 1280, 720, 60, 12000),
        make_preset("quality", "Quality", 1920, 1080, 60, 20000),
    };
    return presets;
}

const std::vector<GameLanguageOption>& GameLanguageOptions()
{
    // Keep this list aligned with NxNow's GameLanguage union and settings UI.
    static const std::vector<GameLanguageOption> languages = {
        {"Auto", "Same as NxNow"},
        {"en_US", "English (US)"},
        {"en_GB", "English (UK)"},
        {"de_DE", "German"},
        {"fr_FR", "French"},
        {"es_ES", "Spanish (Spain)"},
        {"es_MX", "Spanish (Latin America)"},
        {"it_IT", "Italian"},
        {"pt_PT", "Portuguese (Portugal)"},
        {"pt_BR", "Portuguese (Brazil)"},
        {"ru_RU", "Russian"},
        {"pl_PL", "Polish"},
        {"tr_TR", "Turkish"},
        {"ar_SA", "Arabic"},
        {"ja_JP", "Japanese"},
        {"ko_KR", "Korean"},
        {"zh_CN", "Chinese (Simplified)"},
        {"zh_TW", "Chinese (Traditional)"},
        {"th_TH", "Thai"},
        {"vi_VN", "Vietnamese"},
        {"id_ID", "Indonesian"},
        {"cs_CZ", "Czech"},
        {"el_GR", "Greek"},
        {"hu_HU", "Hungarian"},
        {"ro_RO", "Romanian"},
        {"uk_UA", "Ukrainian"},
        {"nl_NL", "Dutch"},
        {"sv_SE", "Swedish"},
        {"da_DK", "Danish"},
        {"fi_FI", "Finnish"},
        {"no_NO", "Norwegian"},
    };
    return languages;
}

std::string GameLanguageLabel(const std::string& code)
{
    const auto& languages = GameLanguageOptions();
    const auto found = std::find_if(
        languages.begin(), languages.end(), [&code](const GameLanguageOption& option) {
            return option.code == code;
        });
    return found == languages.end() ? std::string("English (US)") : found->label;
}

StreamSettings LoadStreamSettings()
{
    JsonPtr root(nullptr, &json_decref);
    const std::string path = GetSettingsPath();
    for (const std::string& candidate : {path, path + ".bak"})
    {
        const std::string body = ReadTextFile(candidate);
        if (body.empty())
            continue;

        json_error_t error {};
        root.reset(json_loads(body.c_str(), 0, &error));
        if (root && json_is_object(root.get()))
            break;
    }
#if defined(NXNOW_MOBILE)
    // Phones and tablets have sharp, high-resolution screens: 1080p at 60 FPS.
    constexpr std::size_t kDefaultPreset = 2;
#else
    constexpr std::size_t kDefaultPreset = 1;
#endif
    if (!root || !json_is_object(root.get()))
        return StreamPresets()[kDefaultPreset];

    StreamSettings settings;
    settings.preset_id    = JsonField(root.get(), "preset_id", settings.preset_id);
    settings.label        = JsonField(root.get(), "label", settings.label);
    settings.width        = JsonInt(root.get(), "width", settings.width);
    settings.height       = JsonInt(root.get(), "height", settings.height);
    settings.fps          = JsonInt(root.get(), "fps", settings.fps);
    settings.bitrate_kbps = JsonInt(root.get(), "bitrate_kbps", settings.bitrate_kbps);
    settings.codec        = JsonField(root.get(), "codec", settings.codec);
#if defined(PLATFORM_IOS)
    // Earlier builds could only store H264: start from the new default once.
    if (JsonInt(root.get(), "video_codec_version", 0) < 1)
        settings.codec = StreamSettings {}.codec;
#endif
    settings.region       = JsonField(root.get(), "region", settings.region);
    settings.audio_enabled = JsonBool(root.get(), "audio_enabled", settings.audio_enabled);
    settings.audio_volume = JsonInt(root.get(), "audio_volume", settings.audio_volume);
#if defined(NXNOW_MOBILE)
    // Phones decode Opus at full scale: the volume is a plain percentage.
    // Earlier builds stored the Switch's 8x-16x boost, far too loud here.
    if (JsonInt(root.get(), "audio_volume_scale_version", 0) < 1)
        settings.audio_volume = 100;
#else
    const int gain_version = JsonInt(root.get(), "audio_gain_version", 0);
    // The old 25-150% scale only reached +3.5 dB. Preserve its relative
    // position while migrating to the useful 1x-8x boost range.
    if (gain_version < 3 && settings.audio_volume > 0 && settings.audio_volume <= 150)
        settings.audio_volume = std::max(100, std::min(800, settings.audio_volume * 4));
    // Version 4 raises the complete range because NVIDIA's decoded PCM is
    // unusually quiet. The previous 6x default becomes the new 12x default.
    if (gain_version < 4 && settings.audio_volume > 0 && settings.audio_volume <= 800)
        settings.audio_volume = std::max(800, std::min(1600, settings.audio_volume * 2));
#endif
    settings.audio_buffer_ms = JsonInt(root.get(), "audio_buffer_ms", settings.audio_buffer_ms);
    settings.microphone_enabled = JsonBool(
        root.get(), "microphone_enabled", settings.microphone_enabled);
    // Version 1 raises the old 40 ms default once. Video no longer waits for
    // the audio clock, so the extra reserve absorbs decode/network bursts
    // without adding video latency.
    if (JsonInt(root.get(), "audio_buffer_version", 0) < 1 && settings.audio_buffer_ms < 60)
        settings.audio_buffer_ms = 60;
    settings.video_backend = JsonField(root.get(), "video_backend", settings.video_backend);
    settings.debug_diagnostics = JsonBool(root.get(), "debug_diagnostics", false);
    settings.stats_overlay_enabled = JsonBool(
        root.get(), "stats_overlay_enabled", settings.stats_overlay_enabled);
    settings.game_language = JsonField(root.get(), "game_language", settings.game_language);
    settings.persist_game_settings = JsonBool(
        root.get(), "persist_game_settings", settings.persist_game_settings);
    settings.controller_layout = JsonField(
        root.get(), "controller_layout", settings.controller_layout);
    // NxNow 0.9 corrects the inherited Xbox default once. Future explicit Xbox
    // selections carry this version and survive subsequent launches.
    if (JsonInt(root.get(), "controller_layout_version", 0) < 1)
        settings.controller_layout = "Switch";
    settings.stream_mode = JsonField(root.get(), "stream_mode", settings.stream_mode);
    settings.image_quality_mode = JsonField(
        root.get(), "image_quality_mode", settings.image_quality_mode);
    settings.interface_language = JsonField(
        root.get(), "interface_language", settings.interface_language);
    // Move older installations to console detection once. Explicit language
    // choices made after this release carry the schema marker below.
    if (JsonInt(root.get(), "interface_language_version", 0) < 1)
        settings.interface_language = "auto";
    // The old English default silently survived launcher-language changes.
    // Explicit selections saved by this version carry a schema marker.
    if (JsonInt(root.get(), "game_language_version", 0) < 1 &&
        settings.game_language == "en_US")
        settings.game_language = "Auto";
    settings.community_proxy_enabled = JsonBool(
        root.get(), "community_proxy_enabled", settings.community_proxy_enabled);
    settings.community_proxy_url = JsonField(
        root.get(), "community_proxy_url", settings.community_proxy_url);
    settings.mouse_speed_percent = JsonInt(root.get(), "mouse_speed_percent", settings.mouse_speed_percent);
    settings.queue_notify_threshold = JsonInt(
        root.get(), "queue_notify_threshold", settings.queue_notify_threshold);
#if defined(NXNOW_MOBILE)
    // Settings saved by the first test builds kept the Switch's 720p profile.
    if (JsonInt(root.get(), "mobile_profile_version", 0) < 1)
    {
        const auto& quality = StreamPresets()[kDefaultPreset];
        settings.preset_id = quality.preset_id;
        settings.label = quality.label;
        settings.width = quality.width;
        settings.height = quality.height;
        settings.fps = quality.fps;
        settings.bitrate_kbps = quality.bitrate_kbps;
    }
#endif
    settings.touch_controls = JsonBool(root.get(), "touch_controls", settings.touch_controls);
    settings.virtual_keyboard = JsonBool(root.get(), "virtual_keyboard", settings.virtual_keyboard);
    settings.keyboard_button = JsonBool(root.get(), "keyboard_button", settings.keyboard_button);
    settings.avoid_notch = JsonBool(root.get(), "avoid_notch", settings.avoid_notch);
    settings.touch_size = JsonInt(root.get(), "touch_size", settings.touch_size);
    settings.touch_opacity = JsonInt(root.get(), "touch_opacity", settings.touch_opacity);
    settings.touch_toggle_opacity = JsonInt(root.get(), "touch_toggle_opacity", settings.touch_toggle_opacity);
    settings.keyboard_button_opacity = JsonInt(
        root.get(), "keyboard_button_opacity", settings.keyboard_button_opacity);
    settings.virtual_keyboard_size = JsonInt(root.get(), "virtual_keyboard_size", settings.virtual_keyboard_size);
    settings.virtual_keyboard_opacity = JsonInt(
        root.get(), "virtual_keyboard_opacity", settings.virtual_keyboard_opacity);
    settings.virtual_keyboard_x = JsonInt(root.get(), "virtual_keyboard_x", settings.virtual_keyboard_x);
    settings.virtual_keyboard_y = JsonInt(root.get(), "virtual_keyboard_y", settings.virtual_keyboard_y);
    settings.touch_layout = JsonField(root.get(), "touch_layout", settings.touch_layout);
    return Sanitize(settings);
}

bool SaveStreamSettings(const StreamSettings& settings)
{
    EnsureAppHome();
    const StreamSettings clean = Sanitize(settings);

    JsonPtr root(json_object(), &json_decref);
    json_object_set_new(root.get(), "preset_id", json_string(clean.preset_id.c_str()));
    json_object_set_new(root.get(), "label", json_string(clean.label.c_str()));
    json_object_set_new(root.get(), "width", json_integer(clean.width));
    json_object_set_new(root.get(), "height", json_integer(clean.height));
    json_object_set_new(root.get(), "fps", json_integer(clean.fps));
    json_object_set_new(root.get(), "bitrate_kbps", json_integer(clean.bitrate_kbps));
    json_object_set_new(root.get(), "codec", json_string(clean.codec.c_str()));
    json_object_set_new(root.get(), "region", json_string(clean.region.c_str()));
    json_object_set_new(root.get(), "audio_enabled", json_boolean(clean.audio_enabled));
    json_object_set_new(root.get(), "audio_volume", json_integer(clean.audio_volume));
    json_object_set_new(root.get(), "audio_gain_version", json_integer(4));
    json_object_set_new(root.get(), "audio_buffer_ms", json_integer(clean.audio_buffer_ms));
    json_object_set_new(root.get(), "audio_buffer_version", json_integer(1));
    json_object_set_new(
        root.get(), "microphone_enabled", json_boolean(clean.microphone_enabled));
    json_object_set_new(root.get(), "video_backend", json_string(clean.video_backend.c_str()));
    json_object_set_new(root.get(), "debug_diagnostics", json_boolean(clean.debug_diagnostics));
    json_object_set_new(
        root.get(), "stats_overlay_enabled", json_boolean(clean.stats_overlay_enabled));
    json_object_set_new(root.get(), "game_language", json_string(clean.game_language.c_str()));
    json_object_set_new(root.get(), "game_language_version", json_integer(1));
    json_object_set_new(
        root.get(), "persist_game_settings", json_boolean(clean.persist_game_settings));
    json_object_set_new(
        root.get(), "controller_layout", json_string(clean.controller_layout.c_str()));
    json_object_set_new(root.get(), "controller_layout_version", json_integer(1));
    json_object_set_new(root.get(), "mouse_speed_percent", json_integer(clean.mouse_speed_percent));
    json_object_set_new(root.get(), "stream_mode", json_string(clean.stream_mode.c_str()));
    json_object_set_new(
        root.get(), "image_quality_mode", json_string(clean.image_quality_mode.c_str()));
    json_object_set_new(
        root.get(), "interface_language", json_string(clean.interface_language.c_str()));
    json_object_set_new(root.get(), "interface_language_version", json_integer(1));
    json_object_set_new(
        root.get(), "community_proxy_enabled", json_boolean(clean.community_proxy_enabled));
    json_object_set_new(
        root.get(), "community_proxy_url", json_string(clean.community_proxy_url.c_str()));
    json_object_set_new(
        root.get(), "queue_notify_threshold", json_integer(clean.queue_notify_threshold));
#if defined(NXNOW_MOBILE)
    json_object_set_new(root.get(), "mobile_profile_version", json_integer(1));
    json_object_set_new(root.get(), "audio_volume_scale_version", json_integer(1));
#if defined(PLATFORM_IOS)
    json_object_set_new(root.get(), "video_codec_version", json_integer(1));
#endif
#endif
    json_object_set_new(root.get(), "touch_controls", json_boolean(clean.touch_controls));
    json_object_set_new(root.get(), "virtual_keyboard", json_boolean(clean.virtual_keyboard));
    json_object_set_new(root.get(), "keyboard_button", json_boolean(clean.keyboard_button));
    json_object_set_new(root.get(), "avoid_notch", json_boolean(clean.avoid_notch));
    json_object_set_new(root.get(), "touch_size", json_integer(clean.touch_size));
    json_object_set_new(root.get(), "touch_opacity", json_integer(clean.touch_opacity));
    json_object_set_new(root.get(), "touch_toggle_opacity", json_integer(clean.touch_toggle_opacity));
    json_object_set_new(root.get(), "keyboard_button_opacity", json_integer(clean.keyboard_button_opacity));
    json_object_set_new(root.get(), "virtual_keyboard_size", json_integer(clean.virtual_keyboard_size));
    json_object_set_new(root.get(), "virtual_keyboard_opacity", json_integer(clean.virtual_keyboard_opacity));
    json_object_set_new(root.get(), "virtual_keyboard_x", json_integer(clean.virtual_keyboard_x));
    json_object_set_new(root.get(), "virtual_keyboard_y", json_integer(clean.virtual_keyboard_y));
    json_object_set_new(root.get(), "touch_layout", json_string(clean.touch_layout.c_str()));

    char* dump = json_dumps(root.get(), JSON_INDENT(2));
    if (!dump)
        return false;

    const std::string path = GetSettingsPath();
    const std::string temporary_path = path + ".tmp";
    std::ofstream stream(temporary_path, std::ios::binary | std::ios::trunc);
    if (!stream.is_open())
    {
        std::free(dump);
        return false;
    }

    stream.write(dump, static_cast<std::streamsize>(std::strlen(dump)));
    stream.flush();
    const bool write_ok = stream.good();
    stream.close();

    std::free(dump);
    if (!write_ok)
    {
        std::remove(temporary_path.c_str());
        return false;
    }

    return storage::ReplaceWithTemporaryFile(temporary_path, path);
}

StreamSettings NextStreamPreset(const StreamSettings& current)
{
    const auto& presets = StreamPresets();
    for (size_t i = 0; i < presets.size(); ++i)
    {
        if (presets[i].preset_id == current.preset_id)
            return presets[(i + 1) % presets.size()];
    }

    return presets.front();
}

std::string FormatStreamSettings(const StreamSettings& settings)
{
    return settings.label + " | " + std::to_string(settings.width) + "x" +
           std::to_string(settings.height) + " @ " + std::to_string(settings.fps) +
           " FPS | " + std::to_string(settings.bitrate_kbps / 1000) + " Mbps | " +
           settings.codec + " | Backend: " + settings.video_backend +
           " | Region: " + settings.region +
           " | Game language: " + settings.game_language +
           " | Save game graphics: " +
           (settings.persist_game_settings ? "On" : "Off") +
           " | Controls: " + settings.controller_layout +
           " | Stream mode: " + video::StreamModeLabel(settings.stream_mode) +
           " | Motion quality: " + settings.image_quality_mode +
           " | Stats overlay: " +
           (settings.stats_overlay_enabled ? "On" : "Off") +
           " | Microphone: " + (settings.microphone_enabled ? "On" : "Off");
           
}

} // namespace nxnow
