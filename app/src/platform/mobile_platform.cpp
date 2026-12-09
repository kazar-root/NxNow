#if defined(NXNOW_MOBILE)

#include "mobile_platform.hpp"

#include <SDL3/SDL.h>
#include <borealis.hpp>
#include <borealis/platforms/sdl/sdl_platform.hpp>
#include <borealis/platforms/sdl/sdl_video.hpp>
#include <romfs/romfs.hpp>

#include <algorithm>

#include <cerrno>
#include <cstring>
#if defined(__ANDROID__)
#include <jni.h>
#endif
#include <sys/stat.h>
#include <unistd.h>

#if defined(PLATFORM_IOS)
// VideoToolbox's own declaration, written here: its header would bring
// CoreFoundation's global names next to Borealis's.
extern "C" unsigned char VTIsHardwareDecodeSupported(uint32_t codec_type);
#endif

namespace nxnow::mobile
{

bool EnterDataDirectory(std::string& error)
{
    char* path = SDL_GetPrefPath("KazaR-RooT", "NxNow");
    if (!path)
    {
        error = std::string("no data folder: ") + SDL_GetError();
        return false;
    }
    const bool entered = chdir(path) == 0;
    if (!entered)
        error = std::string("cannot enter the data folder: ") + std::strerror(errno);
    SDL_free(path);
    if (!entered)
        return false;
    if (mkdir("sdmc:", 0700) != 0 && errno != EEXIST)
    {
        error = std::string("cannot create the data folder: ") + std::strerror(errno);
        return false;
    }
    return true;
}

std::string_view BundledFile(const char* path)
{
    const romfs::Resource& resource = romfs::get(path);
    if (!resource.valid())
        return {};
    return {reinterpret_cast<const char*>(resource.data()), resource.size()};
}

namespace
{
// Borealis passes the SDL events it does not handle itself (touches, typed
// text, the safe area) to a protected member of its platform, reached
// through a subclass.
struct SdlPlatformEvents : brls::SDLPlatform
{
    static brls::Event<SDL_Event*>* Of(brls::Platform* platform)
    {
        return &(static_cast<brls::SDLPlatform*>(platform)->*(&SdlPlatformEvents::otherEvent));
    }
};

SDL_Window* Window()
{
    auto* video = static_cast<brls::SDLVideoContext*>(brls::Application::getPlatform()->getVideoContext());
    return video ? video->getSDLWindow() : nullptr;
}
} // namespace

bool IsTelevision()
{
    static const bool television = SDL_IsTV();
    return television;
}

bool StartTextInput()
{
    SDL_Window* window = Window();
    if (!window)
        return false;
    const SDL_PropertiesID properties = SDL_CreateProperties();
    SDL_SetNumberProperty(properties, SDL_PROP_TEXTINPUT_TYPE_NUMBER, SDL_TEXTINPUT_TYPE_TEXT);
    SDL_SetNumberProperty(properties, SDL_PROP_TEXTINPUT_CAPITALIZATION_NUMBER, SDL_CAPITALIZE_NONE);
    // Corrections would come back as erase-and-retype in the game.
    SDL_SetBooleanProperty(properties, SDL_PROP_TEXTINPUT_AUTOCORRECT_BOOLEAN, false);
    SDL_SetBooleanProperty(properties, SDL_PROP_TEXTINPUT_MULTILINE_BOOLEAN, false);
    const bool started = SDL_StartTextInputWithProperties(window, properties);
    SDL_DestroyProperties(properties);
    return started;
}

void StopTextInput()
{
    if (SDL_Window* window = Window())
        SDL_StopTextInput(window);
}

bool TextInputActive()
{
    SDL_Window* window = Window();
    return window && SDL_TextInputActive(window);
}

bool ScreenKeyboardShown()
{
    SDL_Window* window = Window();
    return window && SDL_ScreenKeyboardShown(window);
}

namespace
{
// Window points (iOS) or pixels (Android) to the pixels Borealis draws in.
float PixelsPerWindowUnit(SDL_Window* window)
{
    int width = 0, height = 0, pixels_wide = 0, pixels_high = 0;
    if (!SDL_GetWindowSize(window, &width, &height) || width <= 0 ||
        !SDL_GetWindowSizeInPixels(window, &pixels_wide, &pixels_high) || pixels_wide <= 0)
        return 1;
    return static_cast<float>(pixels_wide) / static_cast<float>(width);
}

bool g_avoid_notch = false;
bool g_watching_safe_area = false;

void ApplySafeArea()
{
    SDL_Window* window = Window();
    if (!window)
        return;
    float left = 0, top = 0, right = 0;
    int width = 0, height = 0;
    SDL_Rect safe {};
    if (g_avoid_notch && SDL_GetWindowSize(window, &width, &height) && SDL_GetWindowSafeArea(window, &safe) &&
        safe.w > 0 && safe.h > 0)
    {
        const float scale = PixelsPerWindowUnit(window);
        // The same margin on both sides keeps the picture centred, whichever
        // side the notch is on. The home bar at the bottom hides nothing: the
        // full height stays.
        const float side = static_cast<float>(std::max(safe.x, width - safe.x - safe.w)) * scale;
        left = right = side;
        top = static_cast<float>(safe.y) * scale;
    }
    brls::Application::setContentInsets(left, top, right, 0);
}
} // namespace

ScreenInsets ReadScreenInsets()
{
    ScreenInsets insets;
    SDL_Window* window = Window();
    const float window_scale = brls::Application::windowScale;
    int window_width = 0, window_height = 0;
    if (!window || window_scale <= 0 || !SDL_GetWindowSize(window, &window_width, &window_height) ||
        window_width <= 0 || window_height <= 0)
        return insets;
    // Window units to interface units, through Borealis's pixels.
    const float pixels = PixelsPerWindowUnit(window);
    const float units = pixels / window_scale;
    SDL_Rect safe {};
    if (SDL_GetWindowSafeArea(window, &safe) && safe.w > 0 && safe.h > 0)
    {
        // What the interface's own margins leave of the safe area's.
        const auto remaining = [&](int window_units, float content_inset) {
            return std::max(0.0f, static_cast<float>(window_units) * pixels - content_inset) / window_scale;
        };
        insets.left = remaining(safe.x, brls::Application::contentInsetLeft);
        insets.top = remaining(safe.y, brls::Application::contentInsetTop);
        insets.right = remaining(window_width - safe.x - safe.w, brls::Application::contentInsetRight);
        insets.bottom = remaining(window_height - safe.y - safe.h, brls::Application::contentInsetBottom);
    }
    // iOS windows are measured in points already; Android's in pixels,
    // turned into density-independent pixels here.
    float points_wide = static_cast<float>(window_width), points_high = static_cast<float>(window_height);
    float units_per_point = units;
#if defined(__ANDROID__)
    const float density = SDL_GetWindowDisplayScale(window);
    if (density > 0)
    {
        points_wide /= density;
        points_high /= density;
        units_per_point *= density;
    }
#endif
    insets.units_per_point = units_per_point;
    insets.tablet = std::min(points_wide, points_high) >= 600;
    return insets;
}

void FingerToInterface(float window_x, float window_y, float& x, float& y)
{
    const float scale = std::max(0.001f, brls::Application::windowScale);
    x = (window_x * static_cast<float>(brls::Application::windowWidth) - brls::Application::contentInsetLeft) / scale;
    y = (window_y * static_cast<float>(brls::Application::windowHeight) - brls::Application::contentInsetTop) / scale;
}

void SetAvoidNotch(bool avoid)
{
    g_avoid_notch = avoid;
    if (!g_watching_safe_area)
    {
        // Turning the phone round moves the notch to the other side.
        g_watching_safe_area = true;
        SdlPlatformEvents::Of(brls::Application::getPlatform())->subscribe([](SDL_Event* event) {
            if (event && event->type == SDL_EVENT_WINDOW_SAFE_AREA_CHANGED)
                ApplySafeArea();
        });
    }
    ApplySafeArea();
}

} // namespace nxnow::mobile

namespace nxnow::mobile
{
void SetStreamWifiLock(bool held)
{
#if defined(__ANDROID__)
    // NxNowActivity.setStreamWifiLock (app/android/java).
    auto* env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
    auto activity = static_cast<jobject>(SDL_GetAndroidActivity());
    if (!env || !activity)
        return;
    jclass type = env->GetObjectClass(activity);
    const jmethodID method = type ? env->GetStaticMethodID(type, "setStreamWifiLock", "(Z)V") : nullptr;
    if (method)
        env->CallStaticVoidMethod(type, method, held ? JNI_TRUE : JNI_FALSE);
    if (env->ExceptionCheck())
        env->ExceptionClear();
    if (type)
        env->DeleteLocalRef(type);
    env->DeleteLocalRef(activity);
#else
    (void)held;
#endif
}

#if defined(__ANDROID__)
NetworkConnectionInfo ReadNetworkConnection()
{
    // NxNowActivity.connectionInfo (app/android/java): {type, bars}.
    NetworkConnectionInfo info;
    auto* env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
    auto activity = static_cast<jobject>(SDL_GetAndroidActivity());
    if (!env || !activity)
        return info;
    jclass type = env->GetObjectClass(activity);
    const jmethodID method = type ? env->GetStaticMethodID(type, "connectionInfo", "()[I") : nullptr;
    auto values = method ? static_cast<jintArray>(env->CallStaticObjectMethod(type, method)) : nullptr;
    if (env->ExceptionCheck())
    {
        env->ExceptionClear();
        values = nullptr;
    }
    jint read[2] {0, -1};
    if (values && env->GetArrayLength(values) >= 2)
        env->GetIntArrayRegion(values, 0, 2, read);
    if (values)
        env->DeleteLocalRef(values);
    if (type)
        env->DeleteLocalRef(type);
    env->DeleteLocalRef(activity);
    switch (read[0])
    {
    case -1: info.connected = false; break;
    case 1: info.type = NetworkConnectionType::Wifi; break;
    case 2: info.type = NetworkConnectionType::Ethernet; break;
    case 3: info.type = NetworkConnectionType::Cellular; break;
    default: break;
    }
    if (info.type == NetworkConnectionType::Wifi || info.type == NetworkConnectionType::Cellular)
        info.signal_strength = std::clamp(static_cast<int>(read[1]), -1, 3);
    return info;
}
#endif

bool DecodesInHardware(video::VideoCodec codec)
{
#if defined(PLATFORM_IOS)
    const auto four_cc = [](char a, char b, char c, char d) {
        return (static_cast<uint32_t>(static_cast<unsigned char>(a)) << 24) |
               (static_cast<uint32_t>(static_cast<unsigned char>(b)) << 16) |
               (static_cast<uint32_t>(static_cast<unsigned char>(c)) << 8) |
               static_cast<uint32_t>(static_cast<unsigned char>(d));
    };
    switch (codec) {
        case video::VideoCodec::AV1:
            return VTIsHardwareDecodeSupported(four_cc('a', 'v', '0', '1')) != 0;
        case video::VideoCodec::H265:
            return VTIsHardwareDecodeSupported(four_cc('h', 'v', 'c', '1')) != 0;
        case video::VideoCodec::H264:
            break;
    }
    return true;
#else
    // Android keeps H.264 until its decoders are wired for the others.
    return codec == video::VideoCodec::H264;
#endif
}
} // namespace nxnow::mobile

#endif
