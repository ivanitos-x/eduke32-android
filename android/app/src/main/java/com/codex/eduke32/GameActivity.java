package com.codex.eduke32;

import android.graphics.Canvas;
import android.hardware.display.DisplayManager;
import android.view.Display;
import android.view.Surface;
import android.view.SurfaceHolder;
import android.view.WindowManager;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Typeface;
import android.content.Context;
import android.os.Bundle;
import android.os.Build;
import android.os.Handler;
import android.os.Looper;
import android.util.SparseArray;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.widget.RelativeLayout;
import android.window.OnBackInvokedCallback;
import android.window.OnBackInvokedDispatcher;
import org.libsdl.app.SDLActivity;

public final class GameActivity extends SDLActivity {
    private PolymerProbe probe;

    // Called synchronously by Duke's render thread. The native buffer expires on return.
    private boolean probeFrame(java.nio.ByteBuffer pixels, int width, int height, int frame, int lights, int shadows) {
        if (!org.libsdl.app.BuildConfig.DEBUG) return false;
        try {
            if (frame == 0) probe = new PolymerProbe(getFilesDir());
            probe.write(pixels, width, height, frame, lights, shadows);
            return true;
        } catch (Exception failure) {
            android.util.Log.e("PolymerProbe", "Export failed", failure);
            if (probe != null) probe.close();
            return false;
        }
    }
    private static final int ACTION_FIRE = 0;
    private static final int ACTION_JUMP = 1;
    private static final int ACTION_USE = 2;
    private static final int ACTION_CROUCH = 3;
    // Reserved so existing layout slots and native action IDs stay stable.
    static final int LEGACY_SATCHEL_SLOT = 4;
    private static final int ACTION_NEXT_WEAPON = 5;
    private static final int ACTION_KICK = 6;
    private static final int ACTION_MENU_SELECT = 7;
    private static final int ACTION_MENU_BACK = 8;
    private static final int ACTION_MENU_UP = 9;
    private static final int ACTION_MENU_DOWN = 10;
    private static final int ACTION_MENU_LEFT = 11;
    private static final int ACTION_MENU_RIGHT = 12;
    private final Handler mainHandler = new Handler(Looper.getMainLooper());
    private OnBackInvokedCallback systemBackCallback;

    private static native void nativeRuntimeOptions(boolean diagnostics, boolean mp3, int options);
    private static native void nativeWorldTap(float x, float y, float capX, float capY);
    private volatile int worldOptions;
    private boolean interactive() { return (worldOptions & 4) != 0; }
    private boolean hideUse() { return interactive() && (worldOptions & 8) == 0; }
    private volatile boolean diagnosticsEnabled;
    private RuntimeDiagnostics diagnostics;

    // Both options belong to the shared game process, independent of preset.
    public void setRuntimeOptions(int flags) {
        boolean enabled = org.libsdl.app.BuildConfig.DIAGNOSTICS && (flags & 1) != 0;
        diagnosticsEnabled = enabled;
        worldOptions = flags & 28;
        runOnUiThread(() -> {
            if (touchControls != null) {
                touchControls.cancelPointers();
                touchControls.invalidate();
            }
        });
        android.content.SharedPreferences.Editor edit = getSharedPreferences("runtime_options", MODE_PRIVATE)
                .edit().putInt("world", worldOptions).putBoolean("mp3", (flags & 2) != 0);
        if (org.libsdl.app.BuildConfig.DIAGNOSTICS) edit.putBoolean("diagnostics", enabled);
        if (!edit.commit()) DiagnosticApp.stage("Could not save runtime settings");
        if (org.libsdl.app.BuildConfig.DIAGNOSTICS) runOnUiThread(this::syncDiagnostics);
    }

    private void syncDiagnostics() {
        if (!diagnosticsEnabled || isFinishing() || isDestroyed()) {
            if (diagnostics != null) diagnostics.close();
            diagnostics = null;
        } else if (diagnostics == null && mLayout != null && mSurface != null) {
            diagnostics = new RuntimeDiagnostics(this, mLayout, mSurface, touchControls, mainHandler);
        }
    }

    public void updateDiagnostics(String gpu, int renderer, int width, int height, int fps, int hz) {
        if (!org.libsdl.app.BuildConfig.DIAGNOSTICS || !diagnosticsEnabled) return;
        runOnUiThread(() -> {
            if (diagnosticsEnabled && diagnostics != null)
                diagnostics.update(gpu, renderer, width, height, fps, hz);
        });
    }

    private static native void nativeFpsLayout(float x, float y, float size);
    private static native void nativeAction(int action, boolean down);
    private static native void nativeLook(float yaw, float pitch);
    private static native void nativePreferBigCores(boolean enabled);
    private static native void nativeMove(float strafe, float forward);
    private static native void nativeLookJoystick(float yaw, float pitch);
    private static native void nativeReset();
    private static native int nativeTouchMode();
    private static native void nativeCustomAction(int action, boolean down);
    static native String[] nativeGameFunctions();
    private static native void nativeMapZoom(float scale);
    private static native void nativeMapPan(float dx, float dy);
    private static native void nativeMapRotate(float radians);
    private boolean blankTapActive;
    private final java.util.HashMap<Integer,Runnable> pendingTapReleases = new java.util.HashMap<>();
    private void pulseAction(int action) {
        Runnable previous=pendingTapReleases.remove(action);
        if(previous!=null) mainHandler.removeCallbacks(previous);
        else nativeAction(action,true);
        Runnable release=()->{ pendingTapReleases.remove(action); nativeAction(action,false); };
        pendingTapReleases.put(action,release);
        mainHandler.postDelayed(release,100);
    }
    private void releaseTapActions() {
        for(java.util.Map.Entry<Integer,Runnable> entry:pendingTapReleases.entrySet()) {
            mainHandler.removeCallbacks(entry.getValue());
            nativeAction(entry.getKey(),false);
        }
        pendingTapReleases.clear();
    }
    private boolean volumeFireEnabled, volumeFireHeld, touchFireHeld, volumeKeyCaptured;
    private void setFireSource(boolean physical, boolean down) {
        boolean before=volumeFireHeld || touchFireHeld;
        if(physical) volumeFireHeld=down; else touchFireHeld=down;
        boolean after=volumeFireHeld || touchFireHeld;
        if(before!=after) nativeAction(ACTION_FIRE,after);
    }
    private void releaseFireSources() {
        boolean wasHeld=volumeFireHeld || touchFireHeld;
        volumeFireHeld=touchFireHeld=false;
        if(wasHeld) nativeAction(ACTION_FIRE,false);
    }
    @Override public boolean dispatchKeyEvent(android.view.KeyEvent event) {
        if(mBrokenLibraries)return super.dispatchKeyEvent(event);
        if(event.getAction()==android.view.KeyEvent.ACTION_DOWN &&
                (event.getKeyCode()==android.view.KeyEvent.KEYCODE_POWER || event.getKeyCode()==android.view.KeyEvent.KEYCODE_VOLUME_DOWN)) {
            // Release firing when a system screenshot/power chord is starting.
            setFireSource(true,false);volumeKeyCaptured=false;
            return super.dispatchKeyEvent(event);
        }
        if(event.getKeyCode()==android.view.KeyEvent.KEYCODE_VOLUME_UP) {
            if(event.getAction()==android.view.KeyEvent.ACTION_UP && (volumeKeyCaptured || event.isCanceled())) {
                setFireSource(true,false); volumeKeyCaptured=false; return true;
            }
            if(event.getAction()==android.view.KeyEvent.ACTION_DOWN) {
                if(volumeKeyCaptured) return true; // Ignore key repeat, including after a menu opens.
                if(volumeFireEnabled && nativeTouchMode()==5 && event.getRepeatCount()==0) {
                    volumeKeyCaptured=true; setFireSource(true,true); return true;
                }
            }
        }
        return super.dispatchKeyEvent(event);
    }
    @Override public boolean dispatchTouchEvent(MotionEvent event) {
        if (controlLayout != null) return super.dispatchTouchEvent(event);
        if (demoControls != null && demoControls.touch(event)) return true;
        if(mBrokenLibraries)return super.dispatchTouchEvent(event);
        int action = event.getActionMasked();
        if (action == MotionEvent.ACTION_DOWN && nativeTouchMode() == 1) {
            if (touchControls != null) touchControls.cancelPointers();
            blankTapActive = true;
            nativeAction(7, true); // Enter for intros, cinematics and respawn.
            return true;
        }
        if (blankTapActive) {
            if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL) {
                nativeAction(7, false);
                blankTapActive = false;
            }
            return true;
        }
        return super.dispatchTouchEvent(event);
    }
    private TouchControls touchControls;
    private static native long nativeDemoState();
    private static native void nativeDemoPause(boolean paused);
    private static native void nativeDemoSeek(int tick);
    private static native void nativeDemoPreview(int tick);
    private DemoPlaybackControls demoControls;
    private final Runnable refreshTouchVisibility = new Runnable() {
        @Override public void run() {
            if (touchControls != null) touchControls.updateInputMode();
            mainHandler.postDelayed(this, 50);
        }
    };

    private GameSession session;
    private void traceSession(String event) {
        DiagnosticApp.stage("Game session "+event+" pid="+android.os.Process.myPid()
                +" task="+getTaskId()+" activity="+Integer.toHexString(System.identityHashCode(this))
                +" preset="+GamePreset.fromId(getIntent().getStringExtra("game_preset")).id);
    }

    @Override protected void onNewIntent(android.content.Intent intent) {
        super.onNewIntent(intent);
        if (GameSession.expected(this,intent) &&
                !intent.getStringExtra(GameSession.SIGNATURE).equals(getIntent().getStringExtra(GameSession.SIGNATURE))) {
            if (org.libsdl.app.BuildConfig.DIAGNOSTICS && diagnosticsEnabled) traceSession("handoff to "+intent.getStringExtra("game_preset"));
            GameSession.retryAfterExit(this,intent);
            return;
        }
        if (org.libsdl.app.BuildConfig.DIAGNOSTICS && diagnosticsEnabled) traceSession("reattach");
    }

    @Override protected void onResume() {
        super.onResume();
        hideGameSystemBars();
        if(mBrokenLibraries) { DiagnosticApp.stage("Game resume: native libraries unavailable");return; }
        lastReportedRefreshRate=0;
        requestSmoothDisplayMode();
        if (org.libsdl.app.BuildConfig.DIAGNOSTICS && diagnosticsEnabled) traceSession("resume");
        volumeKeyCaptured=false;
        volumeFireEnabled=getSharedPreferences("launcher_settings",Context.MODE_MULTI_PROCESS)
                .getBoolean("volume_up_fire",false);
        nativePreferBigCores(!getIntent().getBooleanExtra("emergency_start",false) && getSharedPreferences("launcher_settings",Context.MODE_MULTI_PROCESS).getBoolean("prefer_big_cores",false));
        if(touchControls!=null) touchControls.loadLayout();
        mainHandler.removeCallbacks(refreshTouchVisibility);
        mainHandler.post(refreshTouchVisibility);
    }

    private ControlLayoutView controlLayout;

    public void openControlLayout() {
        runOnUiThread(() -> {
            if (isFinishing() || mLayout == null || controlLayout != null) return;
            if (touchControls != null) touchControls.cancelPointers();
            controlLayout = new ControlLayoutView(this, this::closeControlLayout);
            mLayout.addView(controlLayout, new android.widget.RelativeLayout.LayoutParams(-1, -1));
        });
    }

    private void closeControlLayout() {
        mLayout.removeView(controlLayout);
        controlLayout = null;
        if (touchControls != null) {
            touchControls.loadLayout();
            touchControls.invalidate();
        }
    }

    @Override protected void onPause() {
        if(mBrokenLibraries) { super.onPause();return; }
        if (org.libsdl.app.BuildConfig.DIAGNOSTICS && diagnosticsEnabled) traceSession("pause");
        releaseFireSources();releaseTapActions();volumeKeyCaptured=false;
        if (demoControls != null) demoControls.cancel();
        mainHandler.removeCallbacks(refreshTouchVisibility);
        blankTapActive = false;
        if (touchControls != null) touchControls.cancelPointers();
        super.onPause();
    }
    private static native void nativeDisplayRefreshRate(float rate);
    private DisplayManager displayManager;
    private float requestedRefreshRate;
    private float lastReportedRefreshRate;
    private int menuFrameRate;
    private final DisplayManager.DisplayListener refreshListener = new DisplayManager.DisplayListener() {
        @Override public void onDisplayAdded(int id) { }
        @Override public void onDisplayRemoved(int id) { }
        @Override public void onDisplayChanged(int id) { reportDisplayRefreshRate(); }
    };

    private void reportDisplayRefreshRate() {
        if(mBrokenLibraries)return;
        Display display = getWindowManager().getDefaultDisplay();
        if (display == null) return;
        float actual = display.getRefreshRate();
        nativeDisplayRefreshRate(actual);
        if (org.libsdl.app.BuildConfig.DIAGNOSTICS && diagnosticsEnabled && Math.abs(actual - lastReportedRefreshRate) > .5f) {
            android.util.Log.i("EDuke32", "Display refresh: " + actual + " Hz (requested " + requestedRefreshRate + ")");
            lastReportedRefreshRate = actual;
        }
    }

    public int getMenuCurrentRefreshRate() {
        Display display = getWindowManager().getDefaultDisplay();
        float rate = display == null ? 0 : display.getRefreshRate();
        return Float.isFinite(rate) && rate >= 30 && rate <= 1000 ? Math.round(rate) : 60;
    }

    public int[] getMenuFrameRates() {
        Display display = getWindowManager().getDefaultDisplay();
        if (display == null) return new int[] { 60 };
        Display.Mode current = display.getMode();
        java.util.TreeSet<Integer> rates = new java.util.TreeSet<>();
        for (Display.Mode mode : display.getSupportedModes()) {
            float rate = mode.getRefreshRate();
            if (mode.getPhysicalWidth() == current.getPhysicalWidth()
                    && mode.getPhysicalHeight() == current.getPhysicalHeight()
                    && Float.isFinite(rate) && rate >= 30 && rate <= 1000)
                rates.add(Math.round(rate));
        }
        if (rates.isEmpty()) rates.add(getMenuCurrentRefreshRate());
        return rates.stream().mapToInt(Integer::intValue).toArray();
    }

    private String frameRateKey() {
        return "display_rate_" + getIntent().getStringExtra("game_preset");
    }

    public void setMenuFrameRate(int rate) {
        runOnUiThread(() -> {
            menuFrameRate = rate;
            getSharedPreferences("game_display", MODE_PRIVATE).edit().putInt(frameRateKey(),rate).apply();
            requestSmoothDisplayMode();
        });
    }

    private static native boolean nativeLiveRenderer(int mode, boolean cancel);
    private int liveMode = -1;
    private int videoSerial;
    void requestLiveRenderer(RendererMode target) {
        if (mBrokenLibraries || isFinishing()) return;
        if (target.id.equals(getIntent().getStringExtra("session_renderer")) && liveMode < 0) return;
        // The shared transition changes renderer, but cannot renegotiate EGL color depth.
        if (target == RendererMode.POLYMOST_16 || RendererMode.POLYMOST_16.id.equals(
                getIntent().getStringExtra("session_renderer"))) {
            reportVideoError("Color depth changes require a fresh launch. Save and quit when ready. Your game is still running.");
            return;
        }
        int mode = target.ordinal();
        if (liveMode >= 0 || !nativeLiveRenderer(mode, false)) {
            reportVideoError("Video change already pending. Your game is still running.");
            return;
        }
        liveMode = mode;
        final int serial = ++videoSerial;
        DiagnosticApp.stage("Live renderer requested="+target.id);
        mainHandler.postDelayed(() -> {
            if (serial == videoSerial && !isFinishing() && liveMode == mode && nativeLiveRenderer(mode, true)) {
                liveMode = -1;
                reportVideoError("Renderer unchanged. Open Video Mode in the game or launch again inside a level.");
            }
        }, 5000);
    }

    public void onMenuRendererResult(int mode) {
        runOnUiThread(() -> {
            int requested = liveMode;
            liveMode = -1;
            ++videoSerial;
            if (isFinishing() || isDestroyed()) return;
            if (mode < 0 || mode >= RendererMode.values().length) {
                DiagnosticApp.stage("Video transition rejected, previous renderer retained");
                android.widget.Toast.makeText(this, "Renderer could not be changed.", android.widget.Toast.LENGTH_SHORT).show();
                return;
            }
            RendererMode active = RendererMode.values()[mode];
            getIntent().putExtra("session_renderer",active.id);
            if (session != null) session.publish(active.id);
            GameDiagnostics.renderer(this,active.id);
            DiagnosticApp.stage("Video transition active="+active.id);
            if (requested >= 0 && requested != mode)
                reportVideoError("Active mode is "+active.title+". Save and quit to change color depth.");
            android.content.Intent intent = new android.content.Intent(this, RendererPreferenceReceiver.class);
            intent.putExtra("game_preset", getIntent().getStringExtra("game_preset"));
            intent.putExtra("renderer", RendererMode.values()[mode].id);
            sendBroadcast(intent);
        });
    }

    private void requestSmoothDisplayMode() {
        if(mBrokenLibraries || getIntent().getBooleanExtra("emergency_start",false))return;
        Display display = getWindowManager().getDefaultDisplay();
        if (display == null) return;
        Display.Mode current = display.getMode();
        Display.Mode best = current;
        for (Display.Mode candidate : display.getSupportedModes()) {
            if (candidate.getPhysicalWidth() != current.getPhysicalWidth()
                    || candidate.getPhysicalHeight() != current.getPhysicalHeight()) continue;
            if (menuFrameRate > 0) {
                if (Math.abs(candidate.getRefreshRate() - menuFrameRate) < Math.abs(best.getRefreshRate() - menuFrameRate))
                    best = candidate;
            } else if (candidate.getRefreshRate() > best.getRefreshRate()) best = candidate;
        }
        requestedRefreshRate = best.getRefreshRate();
        WindowManager.LayoutParams params = getWindow().getAttributes();
        if (params.preferredDisplayModeId != best.getModeId()
                || Math.abs(params.preferredRefreshRate - requestedRefreshRate) > .5f) {
            params.preferredDisplayModeId = best.getModeId();
            params.preferredRefreshRate = requestedRefreshRate;
            getWindow().setAttributes(params);
        }
        if (Build.VERSION.SDK_INT >= 30 && mSurface != null) {
            Surface surface = mSurface.getHolder().getSurface();
            if (surface.isValid()) {
                if (Build.VERSION.SDK_INT >= 31)
                    surface.setFrameRate(requestedRefreshRate, Surface.FRAME_RATE_COMPATIBILITY_DEFAULT,
                            Surface.CHANGE_FRAME_RATE_ONLY_IF_SEAMLESS);
                else surface.setFrameRate(requestedRefreshRate, Surface.FRAME_RATE_COMPATIBILITY_DEFAULT);
            }
        }
        reportDisplayRefreshRate();
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        if(!hasFocus && !mBrokenLibraries) {
            releaseFireSources();releaseTapActions();volumeKeyCaptured=false;blankTapActive=false;
            if(touchControls!=null)touchControls.cancelPointers();
            nativeReset();
        }
        if (org.libsdl.app.BuildConfig.DIAGNOSTICS && diagnosticsEnabled) DiagnosticApp.stage("Window focus="+hasFocus+" orientation="+getRequestedOrientation());
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) restoreGameWindow();
        if(mBrokenLibraries)return;
        if(hasFocus) {
            setRequestedOrientation(android.content.pm.ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE);
            mainHandler.postDelayed(()->{if(hasWindowFocus())requestSmoothDisplayMode();},200);
        }
    }

    @Override public void setOrientationBis(int w,int h,boolean resizable,String hint) {
        // Never derive game orientation from a transient assistant/power-menu surface.
        setRequestedOrientation(android.content.pm.ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE);
    }

    @Override
    public void onBackPressed() {
        sendMenuBack();
    }

    @Override protected boolean handleKeyboardBack() {
        if (mBrokenLibraries || nativeTouchMode() != TouchControls.TOUCH_CONSOLE) return false;
        sendMenuBack();
        return true;
    }

    private void sendMenuBack() {
        if (controlLayout != null) {
            closeControlLayout();
            return;
        }
        if(mBrokenLibraries) { finish();return; }
        if (nativeTouchMode() == TouchControls.TOUCH_CONSOLE) {
            nativeAction(18, true); // Escape closes the native console.
            nativeAction(18, false);
            return;
        }
        if (org.libsdl.app.BuildConfig.DIAGNOSTICS && diagnosticsEnabled) android.util.Log.i("EDuke32", "Android Back requested");
        pulseAction(ACTION_MENU_BACK);
    }

    @Override
    protected void onCreate(Bundle state) {
        String attempt=DiagnosticApp.attempt(getIntent().getStringExtra(GameSession.REQUEST));
        DiagnosticApp.phase(attempt,"GameActivity.create");
        try { android.system.Os.setenv("EDUKE_LAUNCH_ID",attempt,true); }
        catch(android.system.ErrnoException ignored) { DiagnosticApp.phase(attempt,"GameActivity.no_native_id"); }
        diagnosticsEnabled = org.libsdl.app.BuildConfig.DIAGNOSTICS &&
                (getIntent().getBooleanExtra("session_debug",false) ||
                 getSharedPreferences("runtime_options", MODE_PRIVATE).getBoolean("diagnostics", false));
        DiagnosticApp.stage("GameActivity onCreate; emergency="+getIntent().getBooleanExtra("emergency_start",false));
        if (org.libsdl.app.BuildConfig.DIAGNOSTICS && diagnosticsEnabled) traceSession("create restoredState="+(state!=null));
        if (Build.VERSION.SDK_INT >= 30) {
            android.view.Window w = getWindow();
            WindowManager.LayoutParams attrs = w.getAttributes();
            attrs.layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
            w.setAttributes(attrs);
        }
        menuFrameRate = getSharedPreferences("game_display", MODE_PRIVATE).getInt(frameRateKey(),0);
        super.onCreate(state);
        if (!GameSession.expected(this,getIntent())) {
            DiagnosticApp.phase(attempt,"GameActivity.onCreate finish_invalid_request");
            finishAndRemoveTask(); return;
        }
        if(mBrokenLibraries) { DiagnosticApp.stage("SDL initialization stopped: broken native libraries");return; }
        DiagnosticApp.phase(attempt,"GameActivity.registering");
        session = new GameSession(this);
        hideGameSystemBars();
        DiagnosticApp.stage("SDL Java initialization complete");
        displayManager = (DisplayManager)getSystemService(Context.DISPLAY_SERVICE);
        if (displayManager != null) displayManager.registerDisplayListener(refreshListener, mainHandler);
        requestSmoothDisplayMode();
        if (mSurface != null) mSurface.getHolder().addCallback(new SurfaceHolder.Callback() {
            @Override public void surfaceCreated(SurfaceHolder holder) { if (diagnostics != null) diagnostics.created(); requestSmoothDisplayMode(); }
            @Override public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {
                requestSmoothDisplayMode();
                if (diagnostics != null) diagnostics.traceSurface("changed");
                // The replacement SurfaceView may arrive after window focus.
                if (width >= height && height > 0) mainHandler.post(() -> {
                    if (!hasWindowFocus() || isFinishing() || !holder.getSurface().isValid()) return;
                    restoreGameWindow();
                });
            }
            @Override public void surfaceDestroyed(SurfaceHolder holder) { }
        });
        if (Build.VERSION.SDK_INT >= 33) {
            systemBackCallback = this::sendMenuBack;
            getOnBackInvokedDispatcher().registerOnBackInvokedCallback(
                    OnBackInvokedDispatcher.PRIORITY_OVERLAY, systemBackCallback);
        }
        if (mLayout != null) {
            touchControls = new TouchControls(this);
            mLayout.addView(touchControls,
                    new RelativeLayout.LayoutParams(
                            ViewGroup.LayoutParams.MATCH_PARENT,
                            ViewGroup.LayoutParams.MATCH_PARENT));
        }
        if (mSurface != null && GamePreset.fromId(getIntent().getStringExtra("game_preset")) == GamePreset.DUKE3D)
            demoControls = new DemoPlaybackControls(mSurface, GameActivity::nativeDemoState,
                    GameActivity::nativeDemoPause, GameActivity::nativeDemoSeek, GameActivity::nativeDemoPreview);
        if (org.libsdl.app.BuildConfig.DIAGNOSTICS) syncDiagnostics();
    }

    private void restoreGameWindow() {
        hideGameSystemBars();
        if (Build.VERSION.SDK_INT < 30 || mBrokenLibraries || mSurface == null || mLayout == null) return;
        // A replacement surface can have identical dimensions. Recompute its
        // transparent region in the parent even when no layout bounds changed.
        View decor = getWindow().getDecorView();
        if (diagnostics != null) diagnostics.traceSurface("restore");
        mLayout.requestTransparentRegion(mSurface);
        decor.requestApplyInsets();
        decor.requestLayout();
        decor.invalidate();
        if (diagnostics != null) diagnostics.verifyLater();
    }

    @Override protected boolean managesSystemBars() { return Build.VERSION.SDK_INT >= 30; }

    private void hideGameSystemBars() {
        if (mBrokenLibraries) return;
        android.view.Window window = getWindow();
        if (window == null) return;
        View decor = window.peekDecorView();
        if (decor == null || !decor.isAttachedToWindow()) return;

        if (Build.VERSION.SDK_INT >= 29) window.setNavigationBarContrastEnforced(false);
        window.setNavigationBarColor(Color.TRANSPARENT);
        if (Build.VERSION.SDK_INT >= 30) {
            applyFullscreenLayout();
            window.setStatusBarContrastEnforced(false);
            window.setStatusBarColor(Color.TRANSPARENT);
            window.setDecorFitsSystemWindows(false);
            android.view.WindowInsetsController controller = window.getInsetsController();
            if (controller != null) {
                controller.setSystemBarsBehavior(android.view.WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
                controller.hide(android.view.WindowInsets.Type.systemBars());
            }
        } else {
            decor.setSystemUiVisibility(
                    View.SYSTEM_UI_FLAG_LAYOUT_STABLE | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                    | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_FULLSCREEN
                    | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY);
        }
    }

    @Override
    protected void onDestroy() {
        final String attempt=getIntent().getStringExtra(GameSession.REQUEST);
        DiagnosticApp.phase(attempt,"GameActivity.onDestroy finishing="+isFinishing()+" registered="+(session!=null));
        if (session != null) session.detach();
        if (org.libsdl.app.BuildConfig.DIAGNOSTICS && diagnosticsEnabled) traceSession("destroy finishing="+isFinishing()+" configChange="+isChangingConfigurations());
        if (Build.VERSION.SDK_INT >= 33 && systemBackCallback != null)
            getOnBackInvokedDispatcher().unregisterOnBackInvokedCallback(systemBackCallback);
        if (displayManager != null) displayManager.unregisterDisplayListener(refreshListener);
        if (diagnostics != null) diagnostics.close();
        diagnostics = null;
        mainHandler.removeCallbacksAndMessages(null);
        if (isFinishing() && !isChangingConfigurations() && session != null) {
            // SDLActivity joins the engine thread without a deadline. A stopped
            // renderer cannot always pump quit (e.g. while blocked in a driver).
            // Only this already-finishing :game process may terminate itself.
            new Thread(() -> {
                android.os.SystemClock.sleep(4000);
                android.util.Log.w("EDuke32","SDL shutdown timeout in finishing game process");
                DiagnosticApp.phase(attempt,"GameActivity.GameExitDeadline kill_shutdown_timeout");
                android.os.Process.killProcess(android.os.Process.myPid());
            }, "GameExitDeadline").start();
        }
        super.onDestroy();
        // Native game engines leave process-wide state behind after SDL exits.
        // This Activity runs in :game, so the launcher remains alive.
        if (isFinishing() && !isChangingConfigurations()) {
            DiagnosticApp.phase(attempt,"GameActivity.onDestroy kill_finished_process");
            android.os.Process.killProcess(android.os.Process.myPid());
        }
    }

    public void reportVideoError(String message) {
        runOnUiThread(() -> android.widget.Toast.makeText(getApplicationContext(), message,
                android.widget.Toast.LENGTH_LONG).show());
    }

    @Override protected boolean cancelSDLLaunch() {
        boolean valid=GameSession.expected(this,getIntent());
        DiagnosticApp.phase(getIntent().getStringExtra(GameSession.REQUEST),"GameActivity.cancelSDLLaunch valid="+valid);
        if (valid) return false;
        GameSession.acknowledgeExpiredTask(this, getIntent());
        DiagnosticApp.stage("Expired SDL launch rejected; returning to launcher");
        return true;
    }

    @Override public void loadLibraries() {
        DiagnosticApp.stage("Loading SDL2 and main native libraries");
        if (!GameSession.expected(this,getIntent()))
            throw new IllegalStateException("Expired game session. Launch the game from the launcher.");
        DiagnosticApp.phase(getIntent().getStringExtra(GameSession.REQUEST),"GameActivity.loadLibraries validated");
        GameDiagnostics.begin(this,getIntent());
        DiagnosticApp.stage("Session preset="+getIntent().getStringExtra("game_preset")
                +" requested renderer="+getIntent().getStringExtra("session_renderer"));
        android.util.Log.i("EDuke32","Validated launch preset="+getIntent().getStringExtra("game_preset"));
        try {
            BatchLaunch.Routing routing=new BatchLaunch.Routing(getIntent().getStringArrayExtra("game_arguments"));
            try {
                if(routing.bank!=null)android.system.Os.setenv("EDUKE_SESSION_BANK",routing.bank,true);
                if(routing.track!=null)android.system.Os.setenv("EDUKE_SESSION_TRACK",routing.track,true);
            } catch(android.system.ErrnoException e){throw new IllegalStateException("Session audio unavailable",e);}
            super.loadLibraries();
            worldOptions = getSharedPreferences("runtime_options", MODE_PRIVATE).getInt("world", 0);
            nativeRuntimeOptions(diagnosticsEnabled, getSharedPreferences("runtime_options", MODE_PRIVATE)
                    .getBoolean("mp3", true), worldOptions);
            DiagnosticApp.stage("Native libraries loaded");
        }
        catch(RuntimeException | LinkageError error) {
            DiagnosticApp.stage("Native load failure: "+android.util.Log.getStackTraceString(error));
            throw error;
        }
    }

    @Override protected String getMainSharedObject() {
        if (GamePreset.fromId(getIntent().getStringExtra("game_preset")) == GamePreset.NBLOOD)
            return getApplicationInfo().nativeLibraryDir + "/libeduke_menu.so";
        return super.getMainSharedObject();
    }

    @Override protected String getMainFunction() {
        return GamePreset.fromId(getIntent().getStringExtra("game_preset")) == GamePreset.NBLOOD
                ? "AndroidRunRegisteredBlood" : super.getMainFunction();
    }

    @Override protected String[] getArguments() {
        java.util.ArrayList<String> args=new java.util.ArrayList<>();
        if (GamePreset.fromId(getIntent().getStringExtra("game_preset")) == GamePreset.NBLOOD) {
            args.add(getIntent().getStringExtra("nblood_data_dir"));
            args.add(getIntent().getStringExtra("nblood_profile_dir"));
        } else {
            args.add("-android-session");
            args.add(getIntent().getStringExtra("game_preset"));
            args.add(getIntent().getStringExtra("session_folder"));
            if(getIntent().getBooleanExtra("emergency_start",false))args.add("-androidsafe");
        }
        String[] gameArgs=getIntent().getStringArrayExtra("game_arguments");
        if(gameArgs!=null)java.util.Collections.addAll(args,new BatchLaunch.Routing(gameArgs).nativeArgs);
        return args.toArray(new String[0]);
    }

    @Override
    protected String[] getLibraries() {
        GamePreset selected = GamePreset.fromId(getIntent().getStringExtra("game_preset"));
        String library = selected == GamePreset.NBLOOD ? "nblood" :
                selected == GamePreset.REDNECK ? "redneck" :
                selected == GamePreset.EXHUMED ? "exhumed" : "main";
        return new String[] { "SDL2", "eduke_menu", library };
    }

    private static final class TouchControls extends View {
        private static final int LOOK=-2, IDLE=-3, EDGE_BACK=-4, MOVE=-5;
        private static final int BUTTON_COUNT=8;
        private static final int CUSTOM_BASE=32;
        private java.util.ArrayList<CustomTouchButtons.Button> customButtons = new java.util.ArrayList<>();
        private String[] gameFunctions;
        private final android.graphics.Paint customPaint = new android.graphics.Paint(android.graphics.Paint.ANTI_ALIAS_FLAG);
        private static final int TOUCH_GAME = TouchScreenMode.GAME, TOUCH_AUTOMAP = TouchScreenMode.AUTOMAP,
                TOUCH_CONSOLE = TouchScreenMode.CONSOLE, TOUCH_USERMAP = TouchScreenMode.USER_MAP;
        private static final int TOUCH_DEATH_PROMPT = 9, TOUCH_DEATH_CAMERA = 10;
        private float deathTouchX, deathTouchY;
        private boolean deathTap;
        private static final int[] GAME_ICONS = ControlLayoutView.EXTRA_ICONS;
        private static final int[] MAP_ICONS = {ControlArtwork.PARENT_FOLDER,
                ControlArtwork.UP, ControlArtwork.DOWN, ControlArtwork.START};
        private static final int[] AUTOMAP_ICONS = {ControlArtwork.MAP};
        private static final int[] GAME_ACTIONS = {13, 14, 15, 16};
        private static final int[] MAP_ACTIONS = {17, ACTION_MENU_UP, ACTION_MENU_DOWN, ACTION_MENU_SELECT};
        private static final int[] AUTOMAP_ACTIONS = {15};
        private final android.view.ScaleGestureDetector mapScale;
        private final SparseArray<Integer> keyPointers = new SparseArray<>();
        private int inputMode;
        private final SparseArray<Pointer> pointers=new SparseArray<>();
        private final ControlArtwork artwork=new ControlArtwork();
        private final GameActivity activity;
        private android.content.SharedPreferences prefs;
        private final float[] xs=new float[BUTTON_COUNT], ys=new float[BUTTON_COUNT];
        private final float[] sizes=new float[BUTTON_COUNT];
        private float moveX,moveY,moveRadius,moveAxisX,moveAxisY;
        private float lookX,lookY,lookRadius,lookAxisX,lookAxisY;
        private boolean gameInputMode;

        private static final class Pointer {
            int role; final float x,y;
            Pointer(int role,float x,float y) { this.role=role; this.x=x; this.y=y; }
        }
        TouchControls(GameActivity context) {
            super(context); activity=context;
            mapScale = new android.view.ScaleGestureDetector(context,
                    new android.view.ScaleGestureDetector.SimpleOnScaleGestureListener() {
                        @Override public boolean onScale(android.view.ScaleGestureDetector gesture) {
                            nativeMapZoom(gesture.getScaleFactor());
                            return true;
                        }
                    });
            mapScale.setQuickScaleEnabled(false);
            mapScale.setStylusScaleEnabled(false);
            prefs=context.getSharedPreferences("touch_controls",Context.MODE_PRIVATE);
            setVisibility(View.VISIBLE); setWillNotDraw(false); setClickable(true);
        }
        void updateInputMode() {
            int mode = nativeTouchMode();
            if (mode != inputMode) {
                cancelPointers();
                deathTap = false;
                inputMode = mode;
                gameInputMode = mode == TOUCH_GAME;
                if (gameInputMode) gameFunctions = nativeGameFunctions();
                // Keep the overlay attached to preserve the software SurfaceView.
                invalidate();
            }
        }
        private float scale(String id) { return Math.max(.65f,Math.min(1.5f,prefs.getFloat("size_"+id,ControlLayoutView.defaultSize(id)))); }
        private float buttonRadius(int i) {
            float r=Math.max(42f,Math.min(getWidth(),getHeight())*.078f);
            return r*sizes[i]*(i==ACTION_MENU_SELECT?.82f:1f);
        }
        private String buttonId(int i) { return i==ACTION_KICK?"kick":i==ACTION_MENU_SELECT?"6":Integer.toString(i); }
        private void loadLayout() {
            customButtons = CustomTouchButtons.load(activity);
            prefs=activity.getSharedPreferences("touch_controls",Context.MODE_MULTI_PROCESS);
            nativeFpsLayout(prefs.getFloat("x_fps",ControlLayoutView.defaultX(ControlLayoutView.FPS)),
                    prefs.getFloat("y_fps",ControlLayoutView.defaultY(ControlLayoutView.FPS)), scale("fps"));
            for(int i=0;i<BUTTON_COUNT;i++) {
                if (i == LEGACY_SATCHEL_SLOT) continue;
                String id=buttonId(i);
                xs[i]=getWidth()*prefs.getFloat("x_"+id,ControlLayoutView.defaultX(i));
                ys[i]=getHeight()*prefs.getFloat("y_"+id,ControlLayoutView.defaultY(i)); sizes[i]=scale(id);
            }
            moveRadius=Math.max(80f,Math.min(getWidth(),getHeight())*.175f)*scale("dpad");
            moveX=getWidth()*prefs.getFloat("x_dpad",ControlLayoutView.defaultX(8));
            moveY=getHeight()*prefs.getFloat("y_dpad",ControlLayoutView.defaultY(8));
            lookRadius=Math.max(64f,Math.min(getWidth(),getHeight())*.14f)*scale("look");
        }
        private float customRadius(CustomTouchButtons.Button button) {
            return Math.max(42f, Math.min(getWidth(), getHeight()) * .078f) * button.size;
        }
        private void setButton(int role, boolean down) {
            if (role >= CUSTOM_BASE) {
                int action = customButtons.get(role - CUSTOM_BASE).resolve(gameFunctions);
                if (action == CustomTouchButtons.SCREENSHOT) {
                    if (down) {
                        SDLActivity.onNativeKeyDown(android.view.KeyEvent.KEYCODE_F12);
                        activity.mainHandler.postDelayed(
                                () -> SDLActivity.onNativeKeyUp(android.view.KeyEvent.KEYCODE_F12), 100);
                    }
                } else {
                    nativeCustomAction(action, down);
                }
            }
            else if (role == ACTION_FIRE) activity.setFireSource(false, down);
            else nativeAction(role, down);
        }
        private int hitButton(float x,float y) {
            for (int i = customButtons.size() - 1; i >= 0; i--) {
                CustomTouchButtons.Button button = customButtons.get(i);
                if (button.resolve(gameFunctions) < 0) continue;
                float dx = x - button.x * getWidth(), dy = y - button.y * getHeight();
                float radius = customRadius(button);
                if (dx * dx + dy * dy <= radius * radius) return CUSTOM_BASE + i;
            }
            int best=-1; float nearest=Float.MAX_VALUE;
            for(int i=0;i<BUTTON_COUNT;i++) {
                if (i == LEGACY_SATCHEL_SLOT) continue;
                if (i == ACTION_USE && activity.hideUse()) continue;
                float dx=x-xs[i],dy=y-ys[i],distance=dx*dx+dy*dy;
                float r=buttonRadius(i)*1.15f;
                if(distance<=r*r && distance<nearest) { best=i; nearest=distance; }
            }
            return best;
        }
        private boolean held(int role) {
            for(int i=0;i<pointers.size();i++) if(pointers.valueAt(i).role==role) return true;
            return false;
        }
        private int tapId = -1;
        private void trackTap(MotionEvent event) {
            if (tapId < 0) return;
            Pointer p = pointers.get(tapId);
            int index = event.findPointerIndex(tapId);
            if (p == null || index < 0 || event.getPointerCount() != 1 ||
                    event.getEventTime() - event.getDownTime() > 220) {
                tapId = -1;
                return;
            }
            int slop = android.view.ViewConfiguration.get(getContext()).getScaledTouchSlop();
            for (int h = event.getHistorySize() - 1; h >= -1; --h) {
                float dx = (h < 0 ? event.getX(index) : event.getHistoricalX(index,h)) - p.x;
                float dy = (h < 0 ? event.getY(index) : event.getHistoricalY(index,h)) - p.y;
                if (dx*dx + dy*dy > slop*slop) { tapId = -1; return; }
            }
            if (event.getActionMasked() == MotionEvent.ACTION_UP) {
                if (activity.interactive() && hitButton(event.getX(),event.getY()) < 0) {
                    float capPixels=12f*getResources().getDisplayMetrics().density;
                    nativeWorldTap(p.x/getWidth(), p.y/getHeight(),capPixels/getWidth(),capPixels/getHeight());
                }
                tapId = -1;
            }
        }
        private void beginPointer(MotionEvent event,int index) {
            int id=event.getPointerId(index); float x=event.getX(index),y=event.getY(index);
            float edge=28f*getResources().getDisplayMetrics().density;
            int button=hitButton(x,y);
            if(button<0 && (x<edge || x>getWidth()-edge)) { pointers.put(id,new Pointer(EDGE_BACK,x,y)); return; }
            if(button>=0) {
                boolean active=held(button); pointers.put(id,new Pointer(button,x,y));
                if(!active) setButton(button, true);
            } else if(x<getWidth()*.40f && !held(MOVE)) {
                pointers.put(id,new Pointer(MOVE,x,y)); moveX=x; moveY=y;
                moveAxisX=moveAxisY=0; nativeMove(0,0);
            } else if(x>=getWidth()*.40f && !held(LOOK)) {
                pointers.put(id,new Pointer(LOOK,x,y)); lookX=x; lookY=y;
                lookAxisX=lookAxisY=0; nativeLookJoystick(0,0);
            } else pointers.put(id,new Pointer(IDLE,x,y));
            int role = pointers.get(id).role;
            if (activity.interactive() && event.getActionMasked() == MotionEvent.ACTION_DOWN &&
                    (role == LOOK || role == MOVE))
                tapId = id;
            invalidate();
        }
        private void movePointer(MotionEvent event,int index) {
            Pointer p=pointers.get(event.getPointerId(index)); if(p==null) return;
            float x=event.getX(index),y=event.getY(index);
            if (event.getPointerId(index) == tapId) return;
            if(p.role==MOVE) updateMove(x,y);
            else if(p.role==LOOK) updateLook(x,y);
            else if(p.role==EDGE_BACK) {
                float density=getResources().getDisplayMetrics().density;
                if((p.x<28f*density && x-p.x>72f*density)
                    || (p.x>getWidth()-28f*density && p.x-x>72f*density)) {
                    activity.sendMenuBack(); p.role=IDLE;
                }
            }
            invalidate();
        }
        private void updateMove(float x,float y) {
            float dx=(x-moveX)/moveRadius,dy=(y-moveY)/moveRadius;
            float distance=(float)Math.sqrt(dx*dx+dy*dy);
            float limit=Math.max(1f,distance);
            moveAxisX=dx/limit; moveAxisY=dy/limit;
            // A radial dead zone preserves direction through diagonals.
            float magnitude=Math.min(1f,Math.max(0f,(distance-.12f)/.88f));
            if(distance>0) nativeMove(dx/distance*magnitude,-dy/distance*magnitude);
            else nativeMove(0,0);
        }
        private void updateLook(float x,float y) {
            float dx=(x-lookX)/lookRadius,dy=(y-lookY)/lookRadius;
            float limit=Math.max(1f,(float)Math.sqrt(dx*dx+dy*dy));
            lookAxisX=dx/limit; lookAxisY=dy/limit;
            nativeLookJoystick(-lookAxisX,lookAxisY);
        }
        private void endPointer(int id) {
            Pointer p=pointers.get(id); if(p==null) return;
            pointers.remove(id);
            if(p.role>=0 && !held(p.role)) setButton(p.role, false);
            if(p.role==MOVE) { moveAxisX=moveAxisY=0; nativeMove(0,0); }
            if(p.role==LOOK) { lookAxisX=lookAxisY=0; nativeLookJoystick(0,0); }
            invalidate();
        }
        private void cancelPointers() {
            tapId = -1;
            if (activity.interactive()) nativeWorldTap(-1,-1,0,0);
            mapPanPointer = -1;
            mapRotationActive = false;
            keyPointers.clear();
            while (pointers.size() != 0) {
                int index = pointers.size() - 1;
                int role = pointers.valueAt(index).role;
                pointers.removeAt(index);
                if (role >= 0 && !held(role)) setButton(role, false);
            }
            moveAxisX=moveAxisY=lookAxisX=lookAxisY=0;
            activity.releaseFireSources();
            nativeMove(0,0); nativeLookJoystick(0,0); nativeReset(); invalidate();
        }
        @Override protected void onSizeChanged(int w,int h,int oldw,int oldh) {
            cancelPointers(); loadLayout();
        }
        private float keyX(int index) {
            if (gameInputMode || inputMode == TOUCH_AUTOMAP) {
                int key = gameInputMode ? index : 2;
                return getWidth() * prefs.getFloat("x_" + ControlLayoutView.extraId(key), ControlLayoutView.extraX(key));
            }
            if (inputMode == TOUCH_USERMAP)
                return getWidth() * (index == 0 ? .14f : index == 3 ? .89f : .77f);
            return getWidth() * (.16f + index * .105f);
        }
        private float keyY(int index) {
            if (gameInputMode || inputMode == TOUCH_AUTOMAP) {
                int key = gameInputMode ? index : 2;
                return getHeight() * prefs.getFloat("y_" + ControlLayoutView.extraId(key), ControlLayoutView.extraY(key));
            }
            if (inputMode == TOUCH_USERMAP)
                return getHeight() * (index == 1 ? .56f : index == 2 ? .83f : .72f);
            return getHeight() * .13f;
        }
        private float keyRadius(int index) {
            float radius = Math.min(getWidth(), getHeight()) * .048f;
            if (gameInputMode || inputMode == TOUCH_AUTOMAP)
                radius *= scale(ControlLayoutView.extraId(gameInputMode ? index : 2));
            return radius;
        }
        private int[] keyActions() {
            return inputMode == TOUCH_USERMAP ? MAP_ACTIONS
                    : inputMode == TOUCH_AUTOMAP ? AUTOMAP_ACTIONS
                    : GAME_ACTIONS;
        }
        private void drawKeys(Canvas canvas) {
            int[] icons = inputMode == TOUCH_USERMAP ? MAP_ICONS
                    : inputMode == TOUCH_AUTOMAP ? AUTOMAP_ICONS
                    : GAME_ICONS;
            int[] actions = keyActions();
            for (int i = 0; i < icons.length; i++)
                artwork.button(canvas, keyX(i), keyY(i), keyRadius(i), icons[i],
                        keyPointers.indexOfValue(actions[i]) >= 0);
        }
        private boolean handleKeys(MotionEvent event) {
            int action = event.getActionMasked(), index = event.getActionIndex();
            int pointer = event.getPointerId(index);
            if (action == MotionEvent.ACTION_DOWN || action == MotionEvent.ACTION_POINTER_DOWN) {
                int[] actions = keyActions();
                for (int i = 0; i < actions.length; i++) {
                    float radius = keyRadius(i);
                    float dx = event.getX(index) - keyX(i);
                    float dy = event.getY(index) - keyY(i);
                    if (dx * dx + dy * dy <= radius * radius) {
                        keyPointers.put(pointer, actions[i]);
                        invalidate();
                        return true;
                    }
                }
            }
            if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_POINTER_UP) {
                Integer key = keyPointers.get(pointer);
                if (key != null) {
                    keyPointers.remove(pointer);
                    invalidate();
                    activity.pulseAction(key);
                    return true;
                }
            }
            return keyPointers.size() != 0 && inputMode != TOUCH_GAME;
        }

        @Override protected void onDraw(Canvas canvas) {
            super.onDraw(canvas);
            if (TouchScreenMode.showsShortcutKeys(inputMode)) drawKeys(canvas);
            if (!gameInputMode) return;
            if(held(MOVE)) artwork.stick(canvas,moveX,moveY,moveRadius,moveAxisX,moveAxisY,true);
            // Only an active touch displays the floating camera stick.
            if(held(LOOK)) artwork.stick(canvas,lookX,lookY,lookRadius,lookAxisX,lookAxisY,true);
            for (int i = 0; i < BUTTON_COUNT; i++)
                if (i != LEGACY_SATCHEL_SLOT && !(i == ACTION_USE && activity.hideUse())) artwork.button(canvas,xs[i],ys[i],buttonRadius(i),i,held(i));
            for (int i = 0; i < customButtons.size(); i++) {
                CustomTouchButtons.Button button = customButtons.get(i);
                if (button.resolve(gameFunctions) < 0) continue;
                CustomTouchButtons.draw(canvas, customPaint, artwork, button, button.x * getWidth(),
                        button.y * getHeight(), customRadius(button), held(CUSTOM_BASE + i));
            }
        }
        private int mapPanPointer = -1;
        private float mapPanX, mapPanY;
        private boolean mapRotationActive;
        private double mapPreviousAngle;

        private void handleMapRotation(MotionEvent event) {
            if (event.getPointerCount() != 2
                    || event.getActionMasked() == MotionEvent.ACTION_POINTER_UP
                    || event.getActionMasked() == MotionEvent.ACTION_CANCEL) {
                mapRotationActive = false;
                return;
            }
            double angle = Math.atan2(event.getY(1) - event.getY(0), event.getX(1) - event.getX(0));
            if (mapRotationActive && event.getActionMasked() == MotionEvent.ACTION_MOVE)
                nativeMapRotate((float) Math.IEEEremainder(angle - mapPreviousAngle, 2 * Math.PI));
            mapPreviousAngle = angle;
            mapRotationActive = true;
        }

        private void handleMapTouch(MotionEvent event) {
            int action = event.getActionMasked();
            mapScale.onTouchEvent(event);
            handleMapRotation(event);
            if (event.getPointerCount() > 1 || action == MotionEvent.ACTION_CANCEL) {
                mapPanPointer = -1;
                if (keyPointers.size() != 0) {
                    keyPointers.clear();
                    invalidate();
                }
                return;
            }
            if (handleKeys(event) || action == MotionEvent.ACTION_UP) {
                mapPanPointer = -1;
                return;
            }
            int pointer = event.getPointerId(0);
            float x = event.getX(), y = event.getY();
            if (action == MotionEvent.ACTION_MOVE && mapPanPointer == pointer && !mapScale.isInProgress())
                nativeMapPan((x - mapPanX) / getWidth(), (y - mapPanY) / getHeight());
            mapPanPointer = pointer;
            mapPanX = x;
            mapPanY = y;
        }

        private void handleDeathPromptTouch(MotionEvent event) {
            float x = event.getX(), y = event.getY();
            float density = getResources().getDisplayMetrics().density;
            switch (event.getActionMasked()) {
                case MotionEvent.ACTION_DOWN:
                    deathTouchX = x;
                    deathTouchY = y;
                    deathTap = true;
                    break;
                case MotionEvent.ACTION_MOVE:
                    if ((deathTouchX < 28 * density && x - deathTouchX > 72 * density)
                            || (deathTouchX > getWidth() - 28 * density && deathTouchX - x > 72 * density)) {
                        deathTap = false;
                        activity.sendMenuBack();
                        deathTouchX = getWidth() / 2f;
                    } else if (Math.hypot(x - deathTouchX, y - deathTouchY)
                            > android.view.ViewConfiguration.get(getContext()).getScaledTouchSlop()) {
                        deathTap = false;
                    }
                    break;
                case MotionEvent.ACTION_UP:
                    if (deathTap) {
                        activity.pulseAction(ACTION_MENU_SELECT);
                    }
                    deathTap = false;
                    break;
                case MotionEvent.ACTION_POINTER_DOWN:
                case MotionEvent.ACTION_CANCEL:
                    deathTap = false;
                    deathTouchX = getWidth() / 2f;
                    break;
            }
        }

        @Override public boolean onTouchEvent(MotionEvent event) {
            updateInputMode();
            if (event.getActionMasked() == MotionEvent.ACTION_CANCEL && TouchScreenMode.routesShortcutKeys(inputMode)) {
                cancelPointers();
                return true;
            }
            if (event.getPointerCount() == 0) return false;
            if (inputMode == TOUCH_DEATH_PROMPT || inputMode == TOUCH_DEATH_CAMERA) {
                handleDeathPromptTouch(event);
                return true;
            }
            if (inputMode == TOUCH_AUTOMAP) {
                handleMapTouch(event);
                return true;
            }
            if (inputMode == TOUCH_CONSOLE) return true;
            if (gameInputMode) trackTap(event);
            if (TouchScreenMode.routesShortcutKeys(inputMode) && handleKeys(event))
                return true;
            if (!gameInputMode) { return mSurface!=null && mSurface.dispatchTouchEvent(event);
            }
            int action=event.getActionMasked(),index=event.getActionIndex();
            if(action==MotionEvent.ACTION_DOWN || action==MotionEvent.ACTION_POINTER_DOWN) beginPointer(event,index);
            else if(action==MotionEvent.ACTION_MOVE) for(int i=0;i<event.getPointerCount();i++) movePointer(event,i);
            else if(action==MotionEvent.ACTION_UP || action==MotionEvent.ACTION_POINTER_UP) endPointer(event.getPointerId(index));
            else if(action==MotionEvent.ACTION_CANCEL) cancelPointers();
            return true;
        }
    }
}
