#ifdef __SWITCH__
#include <switch.h>
#include <sys/stat.h>
#endif
#ifdef __SWITCH2__
#include <switch2/services/vi2.h>
#endif

#include <curl/curl.h>

#include <borealis.hpp>
#if defined(NXNOW_MOBILE)
// iOS and Android start the app through SDL: main() becomes SDL_main.
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include "platform/mobile_platform.hpp"
#endif
#include <cstdlib>
#include <exception>
#include <fstream>
#include <string>
#include <utility>

#include "main_activity.hpp"
#include "app_paths.hpp"
#include "cover_image_cache.hpp"
#include "gfn_client.hpp"
#include "home_shortcut.hpp"
#include "localization.hpp"
#include "stream_diagnostics.hpp"
#include "stream_settings.hpp"
#include "ui_theme.hpp"

namespace
{

void EnsureLogDirectory()
{
    nxnow::PrepareAppStorage();
    // QR device authorization never needs an account password. Remove any
    // legacy quick-login vault left by older builds before the UI starts.
    nxnow::GfnClient().ClearAllNativeCredentials();
}

void AppendBootLog(const std::string& line)
{
    EnsureLogDirectory();

    std::ofstream stream(nxnow::AppHomePath() + "/boot.log", std::ios::app);
    if (!stream.is_open())
        return;

    stream << line << '\n';
}

} // namespace

#ifdef __SWITCH__
namespace
{

#ifdef __SWITCH2__
} // namespace

// From Borealis's switch_wrapper.c: the UDP receive buffer the socket driver accepted.
extern "C" u32 brls_switch2_udp_rx_buf_size;

namespace
{

// Switch 2: console mode, window and display sizes, refresh rate and UDP buffer, for
// testers' boot logs.
void AppendSwitch2DisplayLog()
{
    u32 width = 0, height = 0;
    nwindowGetDimensions(nwindowGetDefault(), &width, &height);
    s32 default_width = 0, default_height = 0;
    appletGetDefaultDisplayResolution(&default_width, &default_height);
    u32 hz = 0;
    bool vrr = false;
    Vi2Display* display = nullptr;
    if (R_SUCCEEDED(nwindowGetVi2Display(nwindowGetDefault(), &display)))
        vi2QueryDisplayRefreshRate(display, &hz, &vrr);
    AppendBootLog(std::string("switch2: mode=") +
                  (appletGetOperationMode() == AppletOperationMode_Handheld ? "handheld" : "docked") +
                  " window=" + std::to_string(width) + "x" + std::to_string(height) +
                  " default=" + std::to_string(default_width) + "x" + std::to_string(default_height) +
                  " refresh=" + std::to_string(hz) + "Hz vrr=" + (vrr ? "on" : "off") +
                  " udp_rx=" + std::to_string(brls_switch2_udp_rx_buf_size));
}
#endif

void ShowStartupFailure(const std::string& message)
{
    AppendBootLog("startup failure: " + message);

    consoleInit(nullptr);
    consoleClear();
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);

    PadState pad;
    padInitializeDefault(&pad);

    printf("NxNow failed to start.\n\n");
    printf("%s\n\n", message.c_str());
    printf("A boot log was written to:\n");
    printf("sdmc:/switch/NXNow/boot.log\n\n");
    printf("Press PLUS or B to exit.\n");

    while (appletMainLoop())
    {
        padUpdate(&pad);
        const u64 down = padGetButtonsDown(&pad);
        if (down & (HidNpadButton_Plus | HidNpadButton_B))
            break;

        consoleUpdate(nullptr);
    }

    consoleExit(nullptr);
}

} // namespace
#else
namespace
{

void ShowStartupFailure(const std::string& message)
{
    AppendBootLog("startup failure: " + message);
#if defined(NXNOW_MOBILE)
    const std::string text = "NxNow failed to start.\n\n" + message;
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "NxNow", text.c_str(), nullptr);
#endif
}

} // namespace
#endif

int main(int argc, char* argv[])
{
    if (argc > 0 && argv && argv[0])
        nxnow::shortcut::SetExecutablePath(argv[0]);
    auto launch_request = nxnow::shortcut::ReadLaunchRequest(argc, argv);

#if defined(NXNOW_MOBILE)
    std::string data_error;
    if (!nxnow::mobile::EnterDataDirectory(data_error))
    {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "NxNow", data_error.c_str(), nullptr);
        return EXIT_FAILURE;
    }
#endif
#if defined(__ANDROID__)
    // Back (the remote's button, the phone's back gesture) is Borealis's B:
    // it goes back a screen instead of sending NxNow to the background.
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
#endif
    nxnow::PrepareAppStorage();
    AppendBootLog("boot: entered main()");

#ifdef __SWITCH__
    appletSetWirelessPriorityMode(AppletWirelessPriorityMode_OptimizedForWlan);
#endif

    brls::Logger::setLogLevel(brls::LogLevel::LOG_DEBUG);

    try
    {
        AppendBootLog("boot: calling curl_global_init()");

        if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK)
        {
            ShowStartupFailure("curl_global_init failed");
            return EXIT_FAILURE;
        }

        AppendBootLog("boot: curl_global_init ok");
        AppendBootLog("boot: calling brls::Application::init()");

        if (!brls::Application::init())
        {
            ShowStartupFailure("brls::Application::init returned false");
            curl_global_cleanup();
            return EXIT_FAILURE;
        }

        AppendBootLog("boot: brls::Application::init ok");
#if defined(NXNOW_MOBILE)
        // Game sound and microphone (Borealis only starts video, events and controllers).
        if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
            AppendBootLog(std::string("boot: SDL audio unavailable: ") + SDL_GetError());
#endif
        brls::Application::getExitEvent()->subscribe([] {
            nxnow::ShutdownCoverImageWorker();
        });
        AppendBootLog("boot: creating window");

        const nxnow::StreamSettings startup_settings = nxnow::LoadStreamSettings();
        nxnow::SetInterfaceLanguage(startup_settings.interface_language);
        brls::Application::createWindow("NxNow");
#if defined(NXNOW_MOBILE)
        nxnow::mobile::SetAvoidNotch(startup_settings.avoid_notch);
#endif
        nxnow::ui::InitializeThemeAndFonts();
        AppendBootLog("boot: window created");
#ifdef __SWITCH2__
        AppendSwitch2DisplayLog();
#endif

        // Plus is an in-game Xbox Start/Guide input. Borealis otherwise binds
        // BUTTON_START globally to Application::quit() before StreamView sees it.
        brls::Application::setGlobalQuit(false);
        brls::Application::setFPSStatus(false);
        nxnow::SetStreamDiagnosticsEnabled(
            startup_settings.debug_diagnostics);

        AppendBootLog("boot: pushing main activity");
        brls::Application::pushActivity(
            new nxnow::MainActivity(std::move(launch_request)));
        AppendBootLog("boot: main activity pushed");

        while (brls::Application::mainLoop())
            ;

        nxnow::ShutdownCoverImageWorker();
        AppendBootLog("boot: main loop exited");
        curl_global_cleanup();
        return EXIT_SUCCESS;
    }
    catch (const std::exception& ex)
    {
        ShowStartupFailure(std::string("Unhandled exception: ") + ex.what());
    }
    catch (...)
    {
        ShowStartupFailure("Unhandled non-standard exception");
    }

    nxnow::ShutdownCoverImageWorker();
    curl_global_cleanup();
    return EXIT_FAILURE;
}
