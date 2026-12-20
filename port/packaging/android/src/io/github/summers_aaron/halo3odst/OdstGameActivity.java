package io.github.summers_aaron.halo3odst;

import android.app.NativeActivity;
import android.content.res.Configuration;
import android.os.Build;
import android.os.Bundle;
import android.system.ErrnoException;
import android.system.Os;
import java.util.Locale;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowInsetsController;

public final class OdstGameActivity extends NativeActivity {
    private int targetFpsCap = 60;

    @Override protected void onCreate(Bundle state) {
        // NativeActivity starts its game thread in super.onCreate. Pin the same inputs the
        // launcher just verified, including automatic pack selection and relative INI paths.
        String pack = getIntent().getStringExtra("shaderPack");
        String data = getIntent().getStringExtra("userData");
        targetFpsCap = getIntent().getIntExtra("fpsCapHint", 60);
        try {
            if (pack != null) Os.setenv("ODST_SHADER_PACK", pack, true);
            if (data != null) Os.setenv("ODST_DATA", data, true);
            Locale loc = Locale.getDefault();
            if (loc != null) {
                String lang = loc.getLanguage();
                String region = loc.getCountry();
                if (lang != null && lang.length() == 2)
                    Os.setenv("ODST_HOST_LANG", lang.toLowerCase(Locale.ROOT), false);
                if (region != null && region.length() == 2)
                    Os.setenv("ODST_HOST_REGION", region.toUpperCase(Locale.ROOT), false);
            }
        } catch (ErrnoException e) { throw new IllegalStateException(e); }
        super.onCreate(state);
    }

    @Override protected void onResume() {
        super.onResume();
        requestHighRefreshRate();
    }

    @Override public void onConfigurationChanged(Configuration config) {
        super.onConfigurationChanged(config);
        requestHighRefreshRate();
    }

    @SuppressWarnings("deprecation")
    private void requestHighRefreshRate() {
        android.view.Display display = Build.VERSION.SDK_INT >= 30 ? getDisplay() : getWindowManager().getDefaultDisplay();
        if (display == null) return;
        android.view.Display.Mode current = display.getMode();
        android.view.Display.Mode best = current;
        if (targetFpsCap <= 0) {
            // Uncapped: pick highest available refresh rate at the current physical resolution.
            for (android.view.Display.Mode m : display.getSupportedModes()) {
                if (m.getPhysicalWidth() == current.getPhysicalWidth() &&
                    m.getPhysicalHeight() == current.getPhysicalHeight() &&
                    m.getRefreshRate() > best.getRefreshRate()) {
                    best = m;
                }
            }
        } else {
            // Capped (e.g. 60 FPS): pick the lowest refresh mode >= targetFpsCap (at least 60 Hz)
            // so 120 Hz phones don't burn display DPU & SurfaceFlinger power at double the game rate.
            float want = Math.max(60.0f, (float)targetFpsCap);
            android.view.Display.Mode match = null;
            for (android.view.Display.Mode m : display.getSupportedModes()) {
                if (m.getPhysicalWidth() != current.getPhysicalWidth() ||
                    m.getPhysicalHeight() != current.getPhysicalHeight()) continue;
                float hz = m.getRefreshRate();
                if (hz + 0.5f >= want && (match == null || hz < match.getRefreshRate()))
                    match = m;
            }
            if (match != null) best = match;
        }
        android.view.WindowManager.LayoutParams lp = getWindow().getAttributes();
        lp.preferredDisplayModeId = best.getModeId();
        lp.preferredRefreshRate = best.getRefreshRate();
        getWindow().setAttributes(lp);
    }

    // Called via JNI from native when the in-game fps_cap setting changes live.
    @SuppressWarnings("unused")
    void updateTargetFpsCap(final int fpsCap) {
        if (targetFpsCap == fpsCap) return;
        targetFpsCap = fpsCap;
        runOnUiThread(this::requestHighRefreshRate);
    }

    // Queried by native_app_glue when the window or display configuration changes.
    long physicalDisplaySize() {
        android.view.Display.Mode mode = DisplayResolutions.mode(this);
        return ((long)mode.getPhysicalWidth() << 32) | mode.getPhysicalHeight();
    }

    @Override @SuppressWarnings("deprecation")
    public void onWindowFocusChanged(boolean focused) {
        super.onWindowFocusChanged(focused);
        if (!focused) return;
        if (Build.VERSION.SDK_INT >= 30) {
            WindowInsetsController bars = getWindow().getInsetsController();
            if (bars != null) {
                bars.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
                bars.hide(WindowInsets.Type.systemBars());
            }
        } else {
            getWindow().getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_FULLSCREEN |
                    View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY);
        }
    }
}
