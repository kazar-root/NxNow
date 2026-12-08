// SPDX-License-Identifier: GPL-3.0-only
package io.github.kazar_root.nxnow;

import android.content.Context;
import android.net.wifi.WifiManager;
import android.os.Build;
import android.util.Log;

import org.libsdl.app.SDL;
import org.libsdl.app.SDLActivity;

// NxNow on Android: SDL's activity, which loads libSDL3.so and libmain.so
// (NxNow and Borealis) and calls SDL_main.
public class NxNowActivity extends SDLActivity {
    private static WifiManager.WifiLock highPerformanceLock;
    private static WifiManager.WifiLock lowLatencyLock;

    @Override
    protected String[] getLibraries() {
        return new String[] {"SDL3", "main"};
    }

    // NxNow calls this (main thread) when a game stream starts and ends.
    // While held, Wi-Fi power saving and background scans pause: on many
    // TVs and phones they lose bursts of packets, a whole picture each time.
    // Android lifts the low-latency mode by itself in the background.
    public static void setStreamWifiLock(boolean held) {
        try {
            if (held) {
                if (highPerformanceLock == null) {
                    Context context = SDL.getContext().getApplicationContext();
                    WifiManager wifi = (WifiManager) context.getSystemService(Context.WIFI_SERVICE);
                    if (wifi == null)
                        return;
                    highPerformanceLock = wifi.createWifiLock(WifiManager.WIFI_MODE_FULL_HIGH_PERF, "NxNow stream");
                    highPerformanceLock.setReferenceCounted(false);
                    if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q) {
                        lowLatencyLock = wifi.createWifiLock(WifiManager.WIFI_MODE_FULL_LOW_LATENCY, "NxNow stream latency");
                        lowLatencyLock.setReferenceCounted(false);
                    }
                }
                highPerformanceLock.acquire();
                if (lowLatencyLock != null)
                    lowLatencyLock.acquire();
            } else {
                if (highPerformanceLock != null && highPerformanceLock.isHeld())
                    highPerformanceLock.release();
                if (lowLatencyLock != null && lowLatencyLock.isHeld())
                    lowLatencyLock.release();
            }
        } catch (RuntimeException error) {
            Log.w("NxNow", "Wi-Fi lock: " + error);
        }
    }
}
