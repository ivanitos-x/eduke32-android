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

// Compiled only in diagnostics-capable builds. Text updates remain native-driven.
final class RuntimeDiagnostics {
    private final GameActivity activity;
    private final ViewGroup mLayout;
    private final SurfaceView mSurface;
    private final View touchControls;
    private final Handler mainHandler;
    private final TextView label;
    private final TilePreview tilePreview;
    private final FrameGraph frameGraph;
    private final int[] frameHistory = new int[FrameGraphStats.BUFFER_SIZE];
    private int frameSequence = -1;
    private long lastFrameUpdate;
    private boolean frameGraphForeground;
    private static native void nativeSetFrameGraphActive(boolean enabled, boolean reset);
    private static native int nativeReadFrameGraph(int[] history, int knownSequence);
    private final String heading;
    private String displayText = "", tileInfo = "";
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
        label.setId(View.generateViewId());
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
        tilePreview = new TilePreview(a);
        RelativeLayout.LayoutParams tp = new RelativeLayout.LayoutParams(dp(86), dp(107));
        tp.addRule(RelativeLayout.BELOW, label.getId());
        tp.addRule(RelativeLayout.ALIGN_PARENT_RIGHT);
        tp.topMargin = dp(4);
        root.addView(tilePreview, tp);
        frameGraph = new FrameGraph(a);
        RelativeLayout.LayoutParams fp = new RelativeLayout.LayoutParams(dp(196), dp(96));
        fp.addRule(RelativeLayout.BELOW, label.getId());
        fp.addRule(RelativeLayout.ALIGN_PARENT_RIGHT);
        fp.topMargin = dp(4);
        root.addView(frameGraph, fp);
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
        if (tilePreview == null) return; // Insets can arrive during initial attachment.
        RelativeLayout.LayoutParams lp = (RelativeLayout.LayoutParams) tilePreview.getLayoutParams();
        if (lp.rightMargin != side + pad) {
            lp.rightMargin = side + pad;
            tilePreview.setLayoutParams(lp);
        }
        placeFrameGraph();
    }

    // Keep the existing tile preview in its original right-hand position.
    // When visible, move only the graph left of that preview.
    private void placeFrameGraph() {
        if (frameGraph == null || tilePreview == null) return;
        RelativeLayout.LayoutParams tile = (RelativeLayout.LayoutParams) tilePreview.getLayoutParams();
        RelativeLayout.LayoutParams graph = (RelativeLayout.LayoutParams) frameGraph.getLayoutParams();
        int margin = tile.rightMargin + (tilePreview.getVisibility() == View.VISIBLE ? tile.width + dp(4) : 0);
        if (graph.rightMargin != margin) {
            graph.rightMargin = margin;
            frameGraph.setLayoutParams(graph);
        }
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
        displayText = heading + mode + "\n" + line;
        refreshLabel();
    }

    private int dp(float value) {
        return Math.round(value * activity.getResources().getDisplayMetrics().density);
    }
    private void refreshLabel() {
        label.setText(tileInfo.isEmpty() ? displayText :
                displayText.isEmpty() ? tileInfo : displayText + "\n" + tileInfo);
    }
    void updateTileInspector(String info, String caption, int width, int height, int[] pixels) {
        if (closed) return;
        String next = info == null ? "" : info;
        if (!tileInfo.equals(next)) {
            tileInfo = next;
            refreshLabel();
        }
        tilePreview.update(caption, width, height, pixels);
        placeFrameGraph();
    }
    void clearTileInspector() {
        if (!tileInfo.isEmpty()) {
            tileInfo = "";
            refreshLabel();
        }
        tilePreview.clear();
        placeFrameGraph();
    }

    void setFrameGraphForeground(boolean foreground) {
        if (closed || frameGraphForeground == foreground) return;
        frameGraphForeground = foreground;
        resetFrameGraph();
    }
    void resetFrameGraph() {
        if (closed) return;
        mainHandler.removeCallbacks(frameGraph);
        nativeSetFrameGraphActive(frameGraphForeground, true);
        frameSequence = -1;
        lastFrameUpdate = 0;
        frameGraph.clear();
        if (frameGraphForeground) {
            frameGraph.waiting();
            mainHandler.post(frameGraph);
        }
    }
    private void pollFrameGraph() {
        if (closed || !frameGraphForeground) return;
        if (activity.hasWindowFocus() && !activity.isFinishing() && !activity.isDestroyed()) {
            int count = nativeReadFrameGraph(frameHistory, frameSequence);
            long now = android.os.SystemClock.elapsedRealtime();
            if (count >= 0) {
                frameSequence = frameHistory[0];
                frameGraph.update(frameHistory, count);
                lastFrameUpdate = now;
            } else if (count == -2) {
                frameSequence = -1;
                frameGraph.waiting();
            } else if (lastFrameUpdate != 0 && now - lastFrameUpdate >= 1000) {
                // Distinguish a stopped submission stream from a stable FPS.
                frameGraph.markStale();
            }
        }
        mainHandler.postDelayed(frameGraph, 250);
    }

    private final class FrameGraph extends View implements Runnable {
        private final android.graphics.Paint paint = new android.graphics.Paint();
        private final android.graphics.Paint text = new android.graphics.Paint(android.graphics.Paint.ANTI_ALIAS_FLAG);
        private final FrameGraphStats stats = new FrameGraphStats();
        private final int[] values = new int[FrameGraphStats.BUFFER_SIZE];
        private String headline = "", peak = "", cpuLine = "", swapLine = "";
        private boolean stale;

        FrameGraph(GameActivity context) {
            super(context);
            text.setTypeface(Typeface.MONOSPACE);
            text.setTextSize(dp(10));
            text.setColor(Color.WHITE);
            setClickable(false);
            setLongClickable(false);
            setFocusable(false);
            setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO);
            setVisibility(GONE);
        }
        @Override public void run() { pollFrameGraph(); }
        void clear() {
            stats.clear();
            stale = false;
            if (getVisibility() != GONE) setVisibility(GONE);
        }
        void waiting() {
            stats.clear();
            stale = false;
            if (getVisibility() != VISIBLE) setVisibility(VISIBLE);
            invalidate();
        }
        void update(int[] history, int count) {
            if (!stats.update(history, count)) { waiting(); return; }
            System.arraycopy(history, 0, values, 0, FrameGraphStats.HEADER + count * FrameGraphStats.STRIDE);
            stale = false;
            java.util.Locale locale = java.util.Locale.ROOT;
            headline = String.format(locale, "%.1f FPS  %.1f ms", stats.fps, stats.latest / 1000.0);
            peak = String.format(locale, "max %.1f ms   GPU N/A", stats.maximum / 1000.0);
            cpuLine = stats.cpu < 0 ? "CPU thd N/A" : String.format(locale, "CPU thd %.1fms", stats.cpu / 1000.0);
            swapLine = String.format(locale, "Swap wall %.1fms", stats.swap / 1000.0);
            if (getVisibility() != VISIBLE) setVisibility(VISIBLE);
            invalidate();
        }
        void markStale() {
            if (!stale && stats.count > 0) { stale = true; invalidate(); }
        }
        @Override protected void onDraw(android.graphics.Canvas canvas) {
            super.onDraw(canvas);
            float pad = dp(4), w = getWidth(), h = getHeight();
            float top = dp(37), bottom = h-pad;
            if (w <= 2*pad || bottom <= top) return;
            paint.setColor(0xcc111111);
            canvas.drawRect(0, 0, w, h, paint);
            text.setTextSize(dp(10));
            text.setColor(Color.WHITE);
            if (stats.count == 0) {
                canvas.drawText("Waiting for submits", pad, dp(11), text);
                canvas.drawText("GPU N/A", pad, dp(22), text);
                return;
            }
            canvas.drawText(stale ? "No recent submits" : headline, pad, dp(11), text);
            canvas.drawText(peak, pad, dp(22), text);
            text.setTextSize(dp(9));
            text.setColor(0xff5bd8ff);
            canvas.drawText(cpuLine, pad, dp(33), text);
            text.setColor(0xffffb15c);
            canvas.drawText(swapLine, Math.max(w/2f, pad+dp(92)), dp(33), text);
            float width = (w-2*pad)/FrameGraphStats.CAPACITY;
            float height = bottom-top;
            int first = FrameGraphStats.CAPACITY-stats.count;
            for (int i = 0; i < stats.count; ++i) {
                int pos = FrameGraphStats.HEADER + i*FrameGraphStats.STRIDE;
                float x = pad+(first+i)*width;
                float frameHeight = Math.max(1f, height*values[pos]/stats.scale);
                paint.setColor(0xff8b8b8b);
                canvas.drawRect(x, bottom-frameHeight, x+Math.max(1f,width*.9f), bottom, paint);
                if (values[pos+1] >= 0) {
                    float cpuHeight = height*values[pos+1]/stats.scale;
                    paint.setColor(0xff5bd8ff);
                    canvas.drawRect(x, bottom-cpuHeight, x+Math.max(1f,width*.45f), bottom, paint);
                }
                // CPU-thread and swap wall time overlap; never present them
                // as stacked disjoint work or treat the swap wait as GPU time.
                float swapY = bottom-height*values[pos+2]/stats.scale;
                paint.setColor(0xffffb15c);
                canvas.drawRect(x+width*.45f, Math.max(top,swapY-1), x+Math.max(1f,width*.9f), Math.min(bottom,swapY+1), paint);
            }
        }
    }

    // Non-interactive ART preview in the existing diagnostics group. The
    // bitmap is allocated only for new dimensions; drawing uses nearest
    // neighbor and preserves the tile aspect ratio / transparent pixels.
    private final class TilePreview extends View {
        private final android.graphics.Paint pixelPaint = new android.graphics.Paint();
        private final android.graphics.Paint checkerPaint = new android.graphics.Paint();
        private final android.graphics.Paint textPaint = new android.graphics.Paint(android.graphics.Paint.ANTI_ALIAS_FLAG);
        private final android.graphics.Rect dst = new android.graphics.Rect();
        private final android.graphics.Rect clip = new android.graphics.Rect();
        private android.graphics.Bitmap bitmap;
        private String title = "", dimensions = "", caption = "";
        private boolean hasImage;

        TilePreview(GameActivity context) {
            super(context);
            pixelPaint.setFilterBitmap(false);
            pixelPaint.setAntiAlias(false);
            textPaint.setTypeface(Typeface.MONOSPACE);
            textPaint.setTextAlign(android.graphics.Paint.Align.CENTER);
            textPaint.setTextSize(dp(10));
            textPaint.setColor(Color.WHITE);
            textPaint.setShadowLayer(dp(1), 0, dp(1), 0xff000000);
            setClickable(false);
            setLongClickable(false);
            setFocusable(false);
            setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO);
            setVisibility(GONE);
        }
        void clear() {
            hasImage = false;
            caption = title = dimensions = "";
            if (getVisibility() != GONE) setVisibility(GONE);
        }
        void update(String next, int width, int height, int[] pixels) {
            if (next == null || next.isEmpty() || width <= 0 || height <= 0 || width > 96 || height > 96) {
                clear(); return;
            }
            if (pixels != null && pixels.length == width * height) {
                if (bitmap == null || bitmap.getWidth() != width || bitmap.getHeight() != height)
                    bitmap = android.graphics.Bitmap.createBitmap(width, height, android.graphics.Bitmap.Config.ARGB_8888);
                bitmap.setPixels(pixels, 0, width, 0, 0, width, height);
                hasImage = true;
            } else if (!hasImage || !caption.equals(next)) {
                // A callback can be queued across a focus/visibility change.
                // A periodic full native refresh will recover a missing image.
                clear(); return;
            }
            caption = next;
            int cut = caption.indexOf('\n');
            title = cut < 0 ? caption : caption.substring(0, cut);
            dimensions = cut < 0 ? "" : caption.substring(cut + 1);
            if (getVisibility() != VISIBLE) setVisibility(VISIBLE);
            invalidate();
        }
        @Override protected void onDraw(android.graphics.Canvas canvas) {
            super.onDraw(canvas);
            if (!hasImage || bitmap == null) return;
            int side = Math.min(getWidth() - dp(4), dp(80));
            if (side <= 0) return;
            int left = (getWidth() - side) / 2;
            clip.set(left, 0, left + side, side);
            int checker = Math.max(1, side / 8);
            canvas.save();
            canvas.clipRect(clip);
            for (int y = 0; y < side; y += checker)
                for (int x = 0; x < side; x += checker) {
                    checkerPaint.setColor((((x/checker)+(y/checker)) & 1) == 0 ? 0xff191919 : 0xff383838);
                    canvas.drawRect(left+x, y, left+x+checker, y+checker, checkerPaint);
                }
            int w = bitmap.getWidth(), h = bitmap.getHeight();
            float scale = side / (float)Math.max(w, h);
            int sw = Math.max(1, Math.round(scale*w)), sh = Math.max(1, Math.round(scale*h));
            dst.set(left+(side-sw)/2, (side-sh)/2, left+(side-sw)/2+sw, (side-sh)/2+sh);
            canvas.drawBitmap(bitmap, null, dst, pixelPaint);
            canvas.restore();
            canvas.drawText(title, getWidth()/2f, side+dp(11), textPaint);
            canvas.drawText(dimensions, getWidth()/2f, side+dp(23), textPaint);
        }
    }

    void created() { ++surfaceGeneration; clearTileInspector(); resetFrameGraph(); }
    void verifyLater() {
        mainHandler.removeCallbacks(verifyGameSurface);
        if (!closed) mainHandler.postDelayed(verifyGameSurface, 1200);
    }
    void close() {
        closed = true;
        frameGraphForeground = false;
        nativeSetFrameGraphActive(false, true);
        mainHandler.removeCallbacks(frameGraph);
        frameGraph.clear();
        java.lang.Process child = collector;
        if (child != null) child.destroy();
        mainHandler.removeCallbacks(verifyGameSurface);
        clearTileInspector();
        mLayout.removeView(frameGraph);
        mLayout.removeView(tilePreview);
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
