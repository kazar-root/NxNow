// iPhone and iPad: the network in use, for the top bar and the stats.
// Network.framework tells Wi-Fi, mobile or Ethernet, and CoreTelephony the
// mobile generation ("5G", "4G"). Apple gives apps no signal strength: the
// bars come from iOS's own status bar, read through its private local copy.
// Every step is checked, so a missing one only hides the bars.

#if defined(PLATFORM_IOS)

#include "platform/mobile_platform.hpp"

#import <CoreTelephony/CTTelephonyNetworkInfo.h>
#import <Network/Network.h>
#import <UIKit/UIKit.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <mutex>

namespace nxnow::mobile
{
namespace
{
enum PathKind : int
{
    kPathUnknown,
    kPathOffline,
    kPathWifi,
    kPathCellular,
    kPathEthernet,
    kPathOther,
};

std::atomic<int> g_path {kPathUnknown};
// The status bar's bars, 0 to 3, or -1; read on the main thread only.
std::atomic<int> g_wifi_bars {-1};
std::atomic<int> g_cellular_bars {-1};

// The system's path monitor, started once and kept for the app's lifetime.
void WatchPath()
{
    static std::once_flag started;
    std::call_once(started, [] {
        nw_path_monitor_t monitor = nw_path_monitor_create();
        dispatch_queue_t queue = dispatch_queue_create("nxnow.network", DISPATCH_QUEUE_SERIAL);
        nw_path_monitor_set_queue(monitor, queue);
        nw_path_monitor_set_update_handler(monitor, ^(nw_path_t path) {
            int kind = kPathOther;
            if (nw_path_get_status(path) != nw_path_status_satisfied)
                kind = kPathOffline;
            else if (nw_path_uses_interface_type(path, nw_interface_type_wired))
                kind = kPathEthernet;
            else if (nw_path_uses_interface_type(path, nw_interface_type_wifi))
                kind = kPathWifi;
            else if (nw_path_uses_interface_type(path, nw_interface_type_cellular))
                kind = kPathCellular;
            g_path.store(kind, std::memory_order_relaxed);
        });
        nw_path_monitor_start(monitor);
    });
}

// CTRadioAccessTechnology* names, as the status bar shows them.
std::string Generation(NSString* technology)
{
    if (!technology)
        return {};
    if ([technology hasPrefix:@"CTRadioAccessTechnologyNR"])
        return "5G";
    if ([technology isEqualToString:CTRadioAccessTechnologyLTE])
        return "4G";
    for (NSString* third_generation in @[CTRadioAccessTechnologyWCDMA, CTRadioAccessTechnologyHSDPA,
                                        CTRadioAccessTechnologyHSUPA, CTRadioAccessTechnologyCDMAEVDORev0,
                                        CTRadioAccessTechnologyCDMAEVDORevA, CTRadioAccessTechnologyCDMAEVDORevB,
                                        CTRadioAccessTechnologyeHRPD])
        if ([technology isEqualToString:third_generation])
            return "3G";
    if ([technology isEqualToString:CTRadioAccessTechnologyEdge])
        return "E";
    if ([technology isEqualToString:CTRadioAccessTechnologyGPRS] ||
        [technology isEqualToString:CTRadioAccessTechnologyCDMA1x])
        return "2G";
    return {};
}

// The data line's generation.
std::string MobileGeneration()
{
    static CTTelephonyNetworkInfo* telephony = [[CTTelephonyNetworkInfo alloc] init];
    std::string generation;
    @autoreleasepool
    {
        NSDictionary<NSString*, NSString*>* technologies = telephony.serviceCurrentRadioAccessTechnology;
        NSString* technology = nil;
        if (@available(iOS 13.0, *))
        {
            NSString* line = telephony.dataServiceIdentifier;
            if (line)
                technology = technologies[line];
        }
        if (!technology)
            technology = technologies.allValues.firstObject;
        generation = Generation(technology);
    }
    return generation;
}

// A value of iOS's status bar, by key path; nil if any key is missing.
id StatusBarValue(id object, NSString* key)
{
    if (!object)
        return nil;
    @try
    {
        return [object valueForKey:key];
    }
    @catch (NSException*)
    {
        return nil;
    }
}

// The Wi-Fi (0 to 3) and mobile (0 to 4) bars of iOS's status bar, read
// from a local copy that UIStatusBarManager makes (main thread, UIKit).
void ReadStatusBarBars()
{
    @autoreleasepool
    {
        UIWindowScene* scene = nil;
        for (UIScene* connected in UIApplication.sharedApplication.connectedScenes)
            if ([connected isKindOfClass:UIWindowScene.class])
            {
                scene = (UIWindowScene*)connected;
                break;
            }
        id local = StatusBarValue(scene.statusBarManager, @"createLocalStatusBar");
        id data = StatusBarValue(StatusBarValue(StatusBarValue(local, @"statusBar"), @"_statusBar"), @"currentData");
        // 0 while connected means the status bar gave nothing: no bars then.
        const auto bars = [&](NSString* entry, int most) {
            id value = StatusBarValue(StatusBarValue(data, entry), @"displayValue");
            if (![value isKindOfClass:NSNumber.class])
                return -1;
            const int read = [(NSNumber*)value intValue];
            if (read <= 0 || read > most)
                return -1;
            return std::min(3, (read * 3 + most - 1) / most);
        };
        g_wifi_bars.store(bars(@"wifiEntry", 3), std::memory_order_relaxed);
        g_cellular_bars.store(bars(@"cellularEntry", 4), std::memory_order_relaxed);
        // Once, for the logs: whether this iOS still gives its bars.
        static bool told = false;
        if (!told)
        {
            told = true;
            std::fprintf(stderr, "[NxNow] status bar %s, Wi-Fi bars %d, mobile bars %d\n",
                         data ? "read" : "unavailable", g_wifi_bars.load(), g_cellular_bars.load());
        }
    }
}
} // namespace

NetworkConnectionInfo ReadNetworkConnection()
{
    WatchPath();
    // Every 3 seconds at most, from the main thread (the top bar's frame).
    if (NSThread.isMainThread)
    {
        static auto read_at = std::chrono::steady_clock::time_point {};
        const auto now = std::chrono::steady_clock::now();
        if (now >= read_at)
        {
            read_at = now + std::chrono::seconds(3);
            ReadStatusBarBars();
        }
    }
    NetworkConnectionInfo info;
    switch (g_path.load(std::memory_order_relaxed))
    {
    case kPathOffline:
        info.connected = false;
        break;
    case kPathWifi:
        info.type = NetworkConnectionType::Wifi;
        info.signal_strength = g_wifi_bars.load(std::memory_order_relaxed);
        break;
    case kPathEthernet:
        info.type = NetworkConnectionType::Ethernet;
        break;
    case kPathCellular:
        info.type = NetworkConnectionType::Cellular;
        info.signal_strength = g_cellular_bars.load(std::memory_order_relaxed);
        info.radio = MobileGeneration();
        break;
    default:
        break;
    }
    return info;
}
} // namespace nxnow::mobile

#endif
