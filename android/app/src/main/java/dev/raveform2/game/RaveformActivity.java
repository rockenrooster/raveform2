package dev.raveform2.game;

import android.app.Activity;
import android.content.Context;
import android.media.AudioAttributes;
import android.net.wifi.WifiManager;
import android.os.Build;
import android.os.Bundle;
import android.os.SystemClock;
import android.os.VibrationEffect;
import android.os.Vibrator;
import android.util.Log;
import android.view.Display;
import android.view.SurfaceHolder;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;

import org.libsdl.app.SDLActivity;
import org.libsdl.app.SDLSurface;

/**
 * RAVEFORM 2's activity. SDL runs the native main() on its own thread; this class adds the whole panel, the fastest display mode,
 * arguments from the intent (debuggable builds), haptics, and the hand-over of the surface when the app leaves the screen.
 */
public class RaveformActivity extends SDLActivity {
    private static final String TAG = "RAVEFORM2";

    @Override
    protected String[] getLibraries() {
        return new String[] {"SDL3", "main"};
    }

    /** adb shell am start -n dev.raveform2.game/.RaveformActivity --es args '--scene look --seconds 20' */
    @Override
    protected String[] getArguments() {
        if ((getApplicationInfo().flags & android.content.pm.ApplicationInfo.FLAG_DEBUGGABLE) == 0) {
            return new String[0];
        }
        String args = getIntent() != null ? getIntent().getStringExtra("args") : null;
        args = args == null ? "" : args.trim();
        return args.isEmpty() ? new String[0] : args.split("\\s+");
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        hideSystemBars();
        chooseDisplayMode(0);
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) {
            hideSystemBars();
        }
    }

    @Override
    protected void onDestroy() {
        boolean finishing = isFinishing();
        super.onDestroy();
        if (finishing) {
            System.exit(0);  // SDL cannot start main() twice in one process
        }
    }

    @Override
    protected SDLSurface createSDLSurface(Context context) {
        return new Surface2(context);
    }

    private void hideSystemBars() {
        if (Build.VERSION.SDK_INT >= 30) {
            getWindow().setDecorFitsSystemWindows(false);  // else the window stays inside the hidden bars, below native size
            WindowInsetsController c = getWindow().getInsetsController();
            if (c != null) {
                c.hide(WindowInsets.Type.systemBars());
                c.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
            }
        } else {
            getWindow().getDecorView().setSystemUiVisibility(
                    View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY | View.SYSTEM_UI_FLAG_FULLSCREEN | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                    | View.SYSTEM_UI_FLAG_LAYOUT_STABLE | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION);
        }
    }

    /** The mode of this size nearest `hz`; the fastest for 0. */
    private void chooseDisplayMode(float hz) {
        Display display = Build.VERSION.SDK_INT >= 30 ? getDisplay() : getWindowManager().getDefaultDisplay();
        if (display == null) {
            return;
        }
        Display.Mode now = display.getMode();
        Display.Mode best = now;
        for (Display.Mode m : display.getSupportedModes()) {
            if (m.getPhysicalWidth() != now.getPhysicalWidth() || m.getPhysicalHeight() != now.getPhysicalHeight()) {
                continue;
            }
            boolean better = hz > 0 ? Math.abs(m.getRefreshRate() - hz) < Math.abs(best.getRefreshRate() - hz) : m.getRefreshRate() > best.getRefreshRate();
            if (better) {
                best = m;
            }
        }
        WindowManager.LayoutParams p = getWindow().getAttributes();
        p.preferredDisplayModeId = best.getModeId();
        getWindow().setAttributes(p);
        Log.i(TAG, "display: " + best.getPhysicalWidth() + "x" + best.getPhysicalHeight() + " at " + best.getRefreshRate() + " Hz");
    }

    static void requestRefreshRate(final float hz) {
        final Activity a = mSingleton;
        if (a != null) {
            a.runOnUiThread(() -> ((RaveformActivity) a).chooseDisplayMode(hz));
        }
    }

    /** The camera's hole: pixels taken at the left, top, right and bottom (the hidden bars do not count). */
    static int[] cutout() {
        Activity a = mSingleton;
        WindowInsets w = a != null ? a.getWindow().getDecorView().getRootWindowInsets() : null;
        android.view.DisplayCutout c = w != null ? w.getDisplayCutout() : null;
        return c != null ? new int[] {c.getSafeInsetLeft(), c.getSafeInsetTop(), c.getSafeInsetRight(), c.getSafeInsetBottom()} : new int[4];
    }

    private static WifiManager.MulticastLock sCast;
    private static WifiManager.WifiLock sAwake;

    /** Two players: many radios drop broadcasts, and doze between packets, unless they are asked not to. */
    static void wifi(boolean on) {
        Activity a = mSingleton;
        if (a == null) {
            return;
        }
        if (sCast == null) {
            WifiManager w = (WifiManager) a.getApplicationContext().getSystemService(Context.WIFI_SERVICE);
            if (w == null) {
                return;
            }
            sCast = w.createMulticastLock("raveform2");
            sCast.setReferenceCounted(false);
            sAwake = w.createWifiLock(WifiManager.WIFI_MODE_FULL_LOW_LATENCY, "raveform2");
            sAwake.setReferenceCounted(false);
        }
        if (on) {
            sCast.acquire();
            sAwake.acquire();
        } else {
            sCast.release();
            sAwake.release();
        }
    }

    static float refreshRate() {
        Activity a = mSingleton;
        if (a == null) {
            return 0;
        }
        Display d = Build.VERSION.SDK_INT >= 30 ? a.getDisplay() : a.getWindowManager().getDefaultDisplay();
        return d != null ? d.getRefreshRate() : 0;
    }

    // Haptics: 0 tick, 1 knock, 2 hit, 3 flip, 4 the drop, 5 rewind. Built once, played from the UI thread.
    private static final long[][] TIMES = {{7}, {16}, {55}, {12, 34, 26}, {70, 30, 120, 40, 60}, {14, 30, 14, 26, 14, 20, 14, 14, 40}};
    private static final int[][] LEVELS = {{55}, {120}, {255}, {120, 0, 220}, {255, 0, 220, 0, 140}, {60, 0, 90, 0, 130, 0, 180, 0, 255}};
    private static VibrationEffect[] sEffects;
    private static Vibrator sVibrator;
    private static AudioAttributes sUse;

    static void haptic(final int kind) {
        View v = mSurface;
        if (v != null && kind >= 0 && kind < TIMES.length) {
            v.post(() -> play(kind));
        }
    }

    private static void play(int kind) {
        if (sEffects == null) {
            Activity a = mSingleton;
            if (a == null) {
                return;
            }
            sEffects = new VibrationEffect[TIMES.length];
            Vibrator vib = (Vibrator) a.getSystemService(Context.VIBRATOR_SERVICE);
            if (vib == null || !vib.hasVibrator()) {
                return;
            }
            boolean amp = vib.hasAmplitudeControl();
            for (int i = 0; i < TIMES.length; ++i) {
                long[] wave = new long[TIMES[i].length + 1];
                int[] lv = new int[wave.length];
                for (int k = 0; k < TIMES[i].length; ++k) {
                    wave[k + 1] = TIMES[i][k];
                    lv[k + 1] = amp ? LEVELS[i][k] : (LEVELS[i][k] > 0 ? 255 : 0);
                }
                sEffects[i] = VibrationEffect.createWaveform(wave, lv, -1);
            }
            sUse = new AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_GAME).build();
            sVibrator = vib;
        }
        if (sVibrator != null) {
            sVibrator.vibrate(sEffects[kind], sUse);
        }
    }

    static native boolean nativeWaitSurfaceReleased(int ms);

    // ---- The updater ----------------------------------------------------------------------------------------------------------
    // A release reads the newest release's tag (build-<n>) on GitHub when it starts, and when the player comes back to it after a while;
    // the title shows UPDATE while n is higher than its own number. Nothing is sent but the request. Without an answer it asks again,
    // five times in three minutes: a phone that has just left a tunnel has no network yet.
    private static final String REPO = "rockenrooster/raveform2", ASSET = "raveform2.apk";

    static native void nativeUpdateFound(int build);

    /** 0..1 while the new release is downloaded, -1 when it is not. */
    static native void nativeUpdateProgress(float share);

    private static boolean sLooks, sLooking;  // this build looks for newer ones; it is doing so now
    private static long sAnswered;            // when GitHub last answered (0: never)

    private static synchronized boolean mayLook() {
        sLooks = true;
        if (sLooking || (sAnswered != 0 && SystemClock.elapsedRealtime() - sAnswered < 20 * 60 * 1000)) {
            return false;
        }
        return sLooking = true;
    }

    private static synchronized void looked(boolean answered) {
        sLooking = false;
        if (answered) {
            sAnswered = SystemClock.elapsedRealtime();
        }
    }

    static void checkForUpdate() {
        if (!mayLook()) {
            return;
        }
        new Thread(() -> {
            int build = -1;
            try {
                for (int pause : new int[] {0, 4, 15, 40, 120}) {
                    Thread.sleep(pause * 1000L);
                    build = newestBuild();
                    if (build >= 0) {
                        Log.i(TAG, "update: the newest release is build " + build);
                        nativeUpdateFound(build);
                        break;
                    }
                }
            } catch (Throwable t) {  // (it must never take the game down)
                Log.w(TAG, "update: " + t);
            } finally {
                looked(build >= 0);
            }
        }, "raveform2-update").start();
    }

    /** The newest release's number, 0 if it has none, -1 without an answer. */
    private static int newestBuild() {
        java.net.HttpURLConnection c = null;
        try {
            c = (java.net.HttpURLConnection) new java.net.URL("https://api.github.com/repos/" + REPO + "/releases/latest").openConnection();
            c.setConnectTimeout(8000);
            c.setReadTimeout(8000);
            c.setRequestProperty("Accept", "application/vnd.github+json");
            c.setRequestProperty("User-Agent", "raveform2-updater");
            if (c.getResponseCode() != 200) {
                Log.w(TAG, "update: GitHub says " + c.getResponseCode());
                return -1;
            }
            java.io.ByteArrayOutputStream body = new java.io.ByteArrayOutputStream();
            try (java.io.InputStream in = c.getInputStream()) {
                byte[] b = new byte[8192];
                for (int n; (n = in.read(b)) > 0 && body.size() < (1 << 20); ) {
                    body.write(b, 0, n);
                }
            }
            String tag = new org.json.JSONObject(body.toString("UTF-8")).optString("tag_name", "");
            return tag.startsWith("build-") ? Integer.parseInt(tag.substring(6)) : 0;
        } catch (Exception e) {
            Log.w(TAG, "update: no answer yet: " + e);
            return -1;
        } finally {
            if (c != null) {
                c.disconnect();
            }
        }
    }

    @Override
    protected void onResume() {
        super.onResume();
        if (ApkUpdater.allowedNow(this)) {
            startUpdate();
        } else if (sLooks) {
            checkForUpdate();
        }
    }

    /** The title's UPDATE button: download it, check it, open Android's own installer. */
    static void startUpdate() {
        final Activity a = mSingleton;
        if (a == null) {
            return;
        }
        a.runOnUiThread(() -> ApkUpdater.downloadAndInstall(a, REPO, ASSET, new ApkUpdater.Listener() {
            @Override
            public void onProgress(float share) {
                nativeUpdateProgress(share);
            }

            @Override
            public void onFailed(String reason) {
                Log.w(TAG, "update: not installed: " + reason);
                nativeUpdateProgress(-1);
                android.widget.Toast.makeText(a, "Update not installed: " + reason, android.widget.Toast.LENGTH_LONG).show();
            }
        }));
    }

    /** Once surfaceDestroyed() returns nobody may touch the surface: wait until the game has let go of it. */
    static class Surface2 extends SDLSurface {
        Surface2(Context context) {
            super(context);
        }

        @Override
        public void surfaceDestroyed(SurfaceHolder holder) {
            super.surfaceDestroyed(holder);
            if (!nativeWaitSurfaceReleased(2000)) {
                Log.e(TAG, "surface: the game did not let go of it in time");
            }
        }
    }
}
