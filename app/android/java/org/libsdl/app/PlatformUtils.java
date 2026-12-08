// SPDX-License-Identifier: GPL-3.0-only
package org.libsdl.app;

import android.app.Activity;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.net.ConnectivityManager;
import android.net.Network;
import android.net.NetworkCapabilities;
import android.net.Uri;
import android.net.wifi.WifiInfo;
import android.net.wifi.WifiManager;
import android.os.BatteryManager;
import android.os.Build;
import android.os.VibrationEffect;
import android.os.Vibrator;
import android.view.WindowManager;

// The helpers Borealis's Android platform calls by name through JNI
// (extern/borealis/library/lib/platforms/android/android_platform.cpp):
// battery, network, brightness, the browser and the phone's vibrator. Each
// answers something harmless when the phone cannot tell, and none lets an
// exception escape: it would stay pending in the native caller.
public class PlatformUtils {
    private static Context context() {
        return SDL.getContext();
    }

    private static Intent battery() {
        Context context = context();
        if (context == null)
            return null;
        return context.registerReceiver(null, new IntentFilter(Intent.ACTION_BATTERY_CHANGED));
    }

    public static boolean isBatterySupported() {
        try {
            Intent intent = battery();
            return intent != null && intent.getBooleanExtra(BatteryManager.EXTRA_PRESENT, false);
        } catch (Throwable ignored) {
            return false;
        }
    }

    public static int getBatteryLevel() {
        try {
            Intent intent = battery();
            if (intent == null)
                return 100;
            int level = intent.getIntExtra(BatteryManager.EXTRA_LEVEL, -1);
            int scale = intent.getIntExtra(BatteryManager.EXTRA_SCALE, -1);
            return level < 0 || scale <= 0 ? 100 : level * 100 / scale;
        } catch (Throwable ignored) {
            return 100;
        }
    }

    public static boolean isBatteryCharging() {
        try {
            Intent intent = battery();
            if (intent == null)
                return false;
            int status = intent.getIntExtra(BatteryManager.EXTRA_STATUS, -1);
            return status == BatteryManager.BATTERY_STATUS_CHARGING || status == BatteryManager.BATTERY_STATUS_FULL;
        } catch (Throwable ignored) {
            return false;
        }
    }

    private static NetworkCapabilities capabilities() {
        try {
            Context context = context();
            if (context == null)
                return null;
            ConnectivityManager manager = (ConnectivityManager) context.getSystemService(Context.CONNECTIVITY_SERVICE);
            if (manager == null)
                return null;
            Network network = manager.getActiveNetwork();
            return network == null ? null : manager.getNetworkCapabilities(network);
        } catch (Throwable ignored) {
            return null;
        }
    }

    public static boolean isWifiSupported() {
        return true;
    }

    public static boolean isWifiConnected() {
        NetworkCapabilities capabilities = capabilities();
        return capabilities != null && capabilities.hasTransport(NetworkCapabilities.TRANSPORT_WIFI);
    }

    public static boolean isEthernetConnected() {
        NetworkCapabilities capabilities = capabilities();
        return capabilities != null && capabilities.hasTransport(NetworkCapabilities.TRANSPORT_ETHERNET);
    }

    @SuppressWarnings("deprecation")
    public static int getWifiSignalStrength() {
        try {
            Context context = context();
            if (context == null)
                return -100;
            WifiManager wifi = (WifiManager) context.getApplicationContext().getSystemService(Context.WIFI_SERVICE);
            if (wifi == null)
                return -100;
            WifiInfo info = wifi.getConnectionInfo();
            return info == null ? -100 : info.getRssi();
        } catch (Throwable ignored) {
            return -100;
        }
    }

    public static void openBrowser(String url) {
        Context context = context();
        if (context == null || url == null)
            return;
        try {
            Intent intent = new Intent(Intent.ACTION_VIEW, Uri.parse(url));
            intent.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
            context.startActivity(intent);
        } catch (Throwable ignored) {
            // No browser installed.
        }
    }

    public static float getAppScreenBrightness(Activity activity) {
        if (activity == null)
            return 0.0f;
        try {
            float brightness = activity.getWindow().getAttributes().screenBrightness;
            return brightness < 0 ? 0.5f : brightness;
        } catch (Throwable ignored) {
            return 0.5f;
        }
    }

    public static void setAppScreenBrightness(final Activity activity, final float brightness) {
        if (activity == null)
            return;
        activity.runOnUiThread(new Runnable() {
            @Override
            public void run() {
                try {
                    WindowManager.LayoutParams attributes = activity.getWindow().getAttributes();
                    attributes.screenBrightness = Math.max(0.01f, Math.min(1.0f, brightness));
                    activity.getWindow().setAttributes(attributes);
                } catch (Throwable ignored) {
                    // The window is gone.
                }
            }
        });
    }

    private static Vibrator vibrator;

    @SuppressWarnings("deprecation")
    public static void initDeviceRumble() {
        try {
            Context context = context();
            if (context != null && vibrator == null)
                vibrator = (Vibrator) context.getSystemService(Context.VIBRATOR_SERVICE);
        } catch (Throwable ignored) {
            vibrator = null;
        }
    }

    // Strong and weak motors, 0 to 65535: the phone has one, so the stronger wins.
    @SuppressWarnings("deprecation")
    public static void deviceRumble(short low, short high) {
        try {
            if (vibrator == null || !vibrator.hasVibrator())
                return;
            int strength = Math.max(low & 0xFFFF, high & 0xFFFF) >> 8;
            if (strength <= 0) {
                vibrator.cancel();
                return;
            }
            if (Build.VERSION.SDK_INT >= 26)
                vibrator.vibrate(VibrationEffect.createOneShot(1000, Math.max(1, Math.min(255, strength))));
            else
                vibrator.vibrate(1000);
        } catch (Throwable ignored) {
            // No vibrator access.
        }
    }
}
