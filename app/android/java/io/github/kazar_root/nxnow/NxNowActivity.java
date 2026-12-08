// SPDX-License-Identifier: GPL-3.0-only
package io.github.kazar_root.nxnow;

import org.libsdl.app.SDLActivity;

// NxNow on Android: SDL's activity, which loads libSDL3.so and libmain.so
// (NxNow and Borealis) and calls SDL_main.
public class NxNowActivity extends SDLActivity {
    @Override
    protected String[] getLibraries() {
        return new String[] {"SDL3", "main"};
    }
}
