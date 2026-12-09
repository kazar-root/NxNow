// SPDX-License-Identifier: GPL-3.0-only
package io.github.kazar_root.nxnow;

import android.content.Context;
import android.net.ConnectivityManager;
import android.net.Network;
import android.net.NetworkCapabilities;
import android.net.wifi.WifiInfo;
import android.net.wifi.WifiManager;
import android.os.Build;
import android.telephony.SignalStrength;
import android.telephony.TelephonyManager;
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

    // NxNow's top bar asks for this once a second (any thread):
    // {type, bars}. Type: -1 offline, 0 unknown, 1 Wi-Fi, 2 Ethernet,
    // 3 mobile. Bars: 0 to 3, or -1 when unknown.
    @SuppressWarnings("deprecation")
    public static int[] connectionInfo() {
        int[] info = {0, -1};
        try {
            Context context = SDL.getContext().getApplicationContext();
            ConnectivityManager connectivity =
                (ConnectivityManager) context.getSystemService(Context.CONNECTIVITY_SERVICE);
            if (connectivity == null)
                return info;
            Network network = connectivity.getActiveNetwork();
            NetworkCapabilities capabilities = network != null ? connectivity.getNetworkCapabilities(network) : null;
            if (capabilities == null) {
                info[0] = -1;
                return info;
            }
            if (capabilities.hasTransport(NetworkCapabilities.TRANSPORT_ETHERNET)) {
                info[0] = 2;
            } else if (capabilities.hasTransport(NetworkCapabilities.TRANSPORT_WIFI)) {
                info[0] = 1;
                int rssi = Integer.MIN_VALUE;
                if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q)
                    rssi = capabilities.getSignalStrength();
                if (rssi == Integer.MIN_VALUE) {
                    WifiManager wifi = (WifiManager) context.getSystemService(Context.WIFI_SERVICE);
                    WifiInfo connection = wifi != null ? wifi.getConnectionInfo() : null;
                    if (connection != null)
                        rssi = connection.getRssi();
                }
                info[1] = wifiBars(rssi);
            } else if (capabilities.hasTransport(NetworkCapabilities.TRANSPORT_CELLULAR)) {
                info[0] = 3;
                if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) {
                    TelephonyManager telephony =
                        (TelephonyManager) context.getSystemService(Context.TELEPHONY_SERVICE);
                    SignalStrength signal = telephony != null ? telephony.getSignalStrength() : null;
                    // Android's levels 0 to 4, on three bars.
                    if (signal != null)
                        info[1] = Math.min(3, (signal.getLevel() * 3 + 3) / 4);
                }
            }
        } catch (RuntimeException error) {
            // No network service or no permission: the type alone.
        }
        return info;
    }

    // Bars from the RSSI: -60 dBm or more is full, under -80 dBm none.
    private static int wifiBars(int rssi) {
        if (rssi == Integer.MIN_VALUE || rssi >= 0 || rssi <= -127)
            return -1;
        if (rssi >= -60)
            return 3;
        if (rssi >= -70)
            return 2;
        if (rssi >= -80)
            return 1;
        return 0;
    }
}
