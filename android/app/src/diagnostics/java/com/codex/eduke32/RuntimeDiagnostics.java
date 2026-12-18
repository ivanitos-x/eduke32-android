package com.codex.eduke32;

import android.graphics.Color;
import android.graphics.Typeface;
import android.os.Build;
import android.os.Handler;
import android.view.Gravity;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowInsets;
import android.widget.RelativeLayout;
import android.widget.TextView;

// Compiled only in diagnostics-capable builds. No polling or timers for text.
final class RuntimeDiagnostics {
    private final GameActivity activity;
    private final ViewGroup mLayout;
    private final SurfaceView mSurface;
    private final View touchControls;
    private final Handler mainHandler;
    private final TextView label;
    private final String heading;
    private volatile boolean closed;
    private long lastTextUpdate = -1000;

    RuntimeDiagnostics(GameActivity a, ViewGroup root, SurfaceView surface, View controls, Handler handler) {
        activity = a;
        mLayout = root;
        mSurface = surface;
        touchControls = controls;
        mainHandler = handler;
        GamePreset game = GamePreset.fromId(a.getIntent().getStringExtra("game_preset"));
        heading = "DEBUG MODE | " + org.libsdl.app.BuildConfig.VERSION_NAME + " | "
                + (game == GamePreset.NBLOOD ? "NBlood" : game.title) + " | ";
        label = new TextView(a);
        label.setTypeface(Typeface.MONOSPACE);
        label.setTextColor(Color.WHITE);
        label.setTextSize(android.util.TypedValue.COMPLEX_UNIT_DIP, 11);
        label.setShadowLayer(2f, 0f, 1f, 0xcc000000);
        label.setGravity(Gravity.CENTER_HORIZONTAL);
        label.setClickable(false);
        label.setLongClickable(false);
        label.setFocusable(false);
        label.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO);
        label.setOnApplyWindowInsetsListener((view, insets) -> {
            safePadding(insets);
            return insets;
        });
        RelativeLayout.LayoutParams lp = new RelativeLayout.LayoutParams(-1, -2);
        lp.addRule(RelativeLayout.ALIGN_PARENT_TOP);
        root.addView(label, lp);
        safePadding(root.getRootWindowInsets());
        label.requestApplyInsets();
        new Thread(this::collect, "diagnostic-logcat").start();
        verifyLater();
    }

    private void safePadding(WindowInsets insets) {
        int pad = Math.round(4 * activity.getResources().getDisplayMetrics().density);
        int top = 0, side = 0;
        if (insets != null) {
            top = insets.getSystemWindowInsetTop();
            side = Math.max(insets.getSystemWindowInsetLeft(), insets.getSystemWindowInsetRight());
            if (Build.VERSION.SDK_INT >= 28 && insets.getDisplayCutout() != null) {
                android.view.DisplayCutout cut = insets.getDisplayCutout();
                top = Math.max(top, cut.getSafeInsetTop());
                side = Math.max(side, Math.max(cut.getSafeInsetLeft(), cut.getSafeInsetRight()));
            }
        }
        label.setPadding(side + pad, top + pad, side + pad, 0);
    }

    void update(String gpu, int renderer, int width, int height, int fps, int hz) {
        if (closed) return;
        long now = android.os.SystemClock.elapsedRealtime();
        if (now - lastTextUpdate < 1000) return;
        lastTextUpdate = now;
        String mode = renderer == 4 ? "Polymer" : renderer == 3 ? "Polymost" :
                renderer == 0 ? "Classic" : "Renderer " + renderer;
        StringBuilder line = new StringBuilder(Build.MODEL).append(" | Android ").append(Build.VERSION.RELEASE);
        if (gpu != null && !gpu.isEmpty()) line.append(" | ").append(gpu);
        if (width > 0 && height > 0) line.append(" | ").append(width).append('x').append(height);
        if (fps >= 0) line.append(" | ").append(fps).append(" FPS");
        if (hz > 0) line.append(" | ").append(hz).append(" Hz");
        label.setText(heading + mode + "\n" + line);
    }

    void created() { ++surfaceGeneration; }
    void verifyLater() {
        mainHandler.removeCallbacks(verifyGameSurface);
        if (!closed) mainHandler.postDelayed(verifyGameSurface, 1200);
    }
    void close() {
        closed = true;
        java.lang.Process child = collector;
        if (child != null) child.destroy();
        mainHandler.removeCallbacks(verifyGameSurface);
        mLayout.removeView(label);
    }


    // Pipe logcat through the owning game process so it cannot keep writing
    // rotating files after a game switch or process death.
    private volatile java.lang.Process collector;
    private void collect() {
        java.lang.Process child = null;
        try {
            if (closed) return;
            child = new ProcessBuilder("logcat", "-b", "main", "-b", "system", "-b", "crash",
                    "--uid="+android.os.Process.myUid(), "--pid="+android.os.Process.myPid(),
                    "-v", "threadtime", "-T", "1").redirectErrorStream(true).start();
            collector = child;
            if (closed) return;
            java.io.File dir = new java.io.File(activity.getFilesDir(), "diagnostics");
            java.io.File file = new java.io.File(dir, "android-logcat.txt");
            java.io.File previous = new java.io.File(dir, "android-logcat.txt.1");
            try (java.io.InputStream input = child.getInputStream()) {
                byte[] buffer = new byte[8192];
                int n;
                while (!closed && (n = input.read(buffer)) > 0) {
                    if (closed) break;
                    if (file.length() >= 512*1024 && !file.renameTo(previous)) {
                        DiagnosticApp.stage("Cannot rotate diagnostic capture");
                        break;
                    }
                    try (java.io.FileOutputStream stream = new java.io.FileOutputStream(file,true)) {
                        stream.write(buffer,0,n);
                    }
                }
            }
        } catch (Exception e) {
            if (!closed) DiagnosticApp.stage("Logcat unavailable: "+e.getClass().getSimpleName());
        } finally {
            if (child != null) child.destroy();
        }
    }

    private final Runnable verifyGameSurface = this::verifySurface;
    private void verifySurface() {
        if (closed || mSurface == null || !activity.hasWindowFocus() || activity.isFinishing() ||
                !mSurface.getHolder().getSurface().isValid()) return;
        traceSurface("settled");
        android.graphics.Rect frame = mSurface.getHolder().getSurfaceFrame();
        int w = frame.width(), h = frame.height();
        if (w < h || h < 128) return;
        sampleLowerEdge(true, w, h);
        View decor = activity.getWindow().getDecorView();
        sampleLowerEdge(false, decor.getWidth(), decor.getHeight());
    }

    // The app window (including touch controls) and the underlying game
    // surface are separate buffers. Transparent window pixels are not black.
    private void sampleLowerEdge(boolean game, int w, int h) {
        if (w <= 0 || h < 96 || Build.VERSION.SDK_INT < 30) return;
        final int generation = surfaceGeneration;
        android.graphics.Bitmap edge = android.graphics.Bitmap.createBitmap(96, 96,
                android.graphics.Bitmap.Config.ARGB_8888);
        android.graphics.Rect area = new android.graphics.Rect(0,h-96,w,h);
        android.view.PixelCopy.OnPixelCopyFinishedListener done = result -> {
            if (closed || generation != surfaceGeneration) { edge.recycle(); return; }
            int black = 0;
            if (result == android.view.PixelCopy.SUCCESS) {
                outer: for (int y=95; y>=0; --y) {
                    for (int x=0;x<96;++x) if (edge.getPixel(x,y)!=Color.BLACK) break outer;
                    ++black;
                }
            }
            edge.recycle();
            DiagnosticApp.stage("PixelCopy "+(game ? "surface" : "window")+" generation="+generation
                    +" size="+w+"x"+h+" result="+result+" blackRows="+black);
        };
        try {
            if (game) android.view.PixelCopy.request(mSurface,area,edge,done,mainHandler);
            else android.view.PixelCopy.request(activity.getWindow(),area,edge,done,mainHandler);
        } catch (IllegalArgumentException e) { edge.recycle(); }
    }

    private int surfaceGeneration;
    void traceSurface(String phase) {
        if (closed) return;
        if (mSurface == null || Build.VERSION.SDK_INT < 30) return;
        SurfaceHolder holder = mSurface.getHolder();
        View decor = activity.getWindow().peekDecorView();
        if (decor == null || !holder.getSurface().isValid()) return;
        android.view.WindowInsets insets = decor.getRootWindowInsets();
        int[] pos = new int[2];
        mSurface.getLocationOnScreen(pos);
        DiagnosticApp.stage("Surface "+phase+" generation="+surfaceGeneration
                +" frame="+holder.getSurfaceFrame()+" view="+mSurface.getWidth()+"x"+mSurface.getHeight()
                +" at="+pos[0]+","+pos[1]+" decor="+decor.getWidth()+"x"+decor.getHeight()
                +" controls="+(touchControls == null ? "none" : touchControls.getWidth()+"x"+touchControls.getHeight())
                +" layout="+mLayout.getWidth()+"x"+mLayout.getHeight()+" bottomPadding="+mLayout.getPaddingBottom()
                +" nav="+(insets == null ? "unknown" : insets.getInsets(android.view.WindowInsets.Type.navigationBars()))
                +" display="+activity.getWindowManager().getCurrentWindowMetrics().getBounds());
    }

}
