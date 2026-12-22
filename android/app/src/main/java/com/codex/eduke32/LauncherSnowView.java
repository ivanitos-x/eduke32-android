package com.codex.eduke32;

import android.animation.ValueAnimator;
import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Path;
import android.os.Build;
import android.os.SystemClock;
import android.view.View;

import java.util.Random;

/** Drawing only: this activity layer never handles input, and dialogs are above it. */
final class LauncherSnowView extends View {
    static final int BANK_BOTTOM_COLOR = 0xffabc5df;
    private static final int MAX_FLAKES = 42;
    private final Random random = new Random();
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final float density;
    private final float[] x = new float[MAX_FLAKES], y = new float[MAX_FLAKES];
    private final float[] radius = new float[MAX_FLAKES], speed = new float[MAX_FLAKES];
    private final float[] phase = new float[MAX_FLAKES];
    private final int[] alpha = new int[MAX_FLAKES];
    private int count;
    private long lastFrame;
    private float elapsed;
    private boolean running, shown;

    LauncherSnowView(Context context) {
        super(context);
        density = getResources().getDisplayMetrics().density;
        setClickable(false);
        setFocusable(false);
        setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
    }

    void setRunning(boolean value) {
        running = value;
        lastFrame = 0;
        if (value) invalidate();
    }

    @Override public void onVisibilityAggregated(boolean visible) {
        super.onVisibilityAggregated(visible);
        shown = visible;
        lastFrame = 0;
        if (visible && running) invalidate();
    }

    @Override protected void onSizeChanged(int width, int height, int oldWidth, int oldHeight) {
        super.onSizeChanged(width, height, oldWidth, oldHeight);
        count = width == 0 || height == 0 ? 0 : Math.max(14,
                Math.min(MAX_FLAKES, Math.round(width * (height / density) / density / 9700f)));
        for (int i = 0; i < count; i++) {
            x[i] = random.nextFloat() * width;
            y[i] = random.nextFloat() * height;
            radius[i] = density * (.65f + 1.45f * random.nextFloat());
            speed[i] = density * (13f + 24f * random.nextFloat());
            phase[i] = random.nextFloat() * 6.283185f;
            alpha[i] = 76 + random.nextInt(66);
        }
    }

    @Override protected void onDraw(Canvas canvas) {
        super.onDraw(canvas);
        boolean animate = running && shown
                && (Build.VERSION.SDK_INT < 26 || ValueAnimator.areAnimatorsEnabled());
        long now = SystemClock.uptimeMillis();
        float dt = animate && lastFrame != 0 ? Math.min(.055f, (now - lastFrame) * .001f) : 0f;
        lastFrame = animate ? now : 0;
        elapsed += dt;
        float margin = 6f * density;
        for (int i = 0; i < count; i++) {
            x[i] += dt * density * (3.2f + 6.6f * (float)Math.sin(elapsed * .8f + phase[i]));
            y[i] += dt * speed[i];
            if (x[i] < -margin) x[i] += getWidth() + 2f * margin;
            else if (x[i] > getWidth() + margin) x[i] -= getWidth() + 2f * margin;
            if (y[i] > getHeight() + margin) {
                y[i] = -margin;
                x[i] = random.nextFloat() * getWidth();
            }
            float r = radius[i];
            paint.setColor(Color.argb(alpha[i], 226, 240, 255));
            canvas.drawCircle(x[i], y[i], r, paint);
            if (r > density * 1.82f && i % 3 == 0) {
                paint.setStrokeWidth(density * .72f);
                canvas.drawLine(x[i] - 1.9f * r, y[i], x[i] + 1.9f * r, y[i], paint);
                canvas.drawLine(x[i], y[i] - 1.9f * r, x[i], y[i] + 1.9f * r, paint);
            }
        }
        if (animate && count > 0) postInvalidateDelayed(34);
    }

    static View snowbank(Context context) {
        View bank = new View(context) {
            private final Paint snow = new Paint(Paint.ANTI_ALIAS_FLAG);
            private final Path rim = new Path();
            @Override protected void onSizeChanged(int w, int h, int oldw, int oldh) {
                super.onSizeChanged(w, h, oldw, oldh);
                rim.reset();
                rim.moveTo(0f, .34f*h);
                rim.cubicTo(.05f*w, .25f*h, .06f*w, .06f*h, .10f*w, .16f*h);
                rim.cubicTo(.18f*w, .28f*h, .21f*w, .25f*h, .30f*w, .31f*h);
                rim.cubicTo(.40f*w, .38f*h, .49f*w, .22f*h, .58f*w, .29f*h);
                rim.cubicTo(.69f*w, .37f*h, .73f*w, .07f*h, .81f*w, .12f*h);
                rim.cubicTo(.88f*w, .15f*h, .92f*w, .38f*h, w, .23f*h);
                rim.lineTo(w, h);
                rim.lineTo(0, h);
                rim.close();
            }
            @Override protected void onDraw(Canvas canvas) {
                super.onDraw(canvas);
                snow.setColor(0xffcddfee);
                canvas.drawPath(rim, snow);
                snow.setColor(BANK_BOTTOM_COLOR);
                canvas.drawRect(0, getHeight()*.88f, getWidth(), getHeight(), snow);
            }
        };
        bank.setClickable(false);
        bank.setFocusable(false);
        bank.setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
        return bank;
    }

    static Bitmap withFestiveHat(Bitmap banner) {
        Bitmap artwork = banner.copy(Bitmap.Config.ARGB_8888, true);
        if (artwork == null) return banner;
        Canvas c = new Canvas(artwork);
        Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
        c.scale(artwork.getWidth(), artwork.getHeight());
        Path hat = new Path();
        hat.moveTo(.213f, .183f);
        hat.cubicTo(.215f, .109f, .227f, .062f, .249f, .043f);
        hat.cubicTo(.268f, .028f, .295f, .062f, .311f, .033f);
        hat.cubicTo(.322f, .069f, .318f, .112f, .312f, .127f);
        hat.lineTo(.304f, .169f);
        hat.close();
        paint.setColor(0xffcd3947);
        c.drawPath(hat, paint);
        paint.setColor(0xffa22a39);
        Path fold = new Path();
        fold.moveTo(.256f, .153f);
        fold.quadTo(.285f, .124f, .311f, .033f);
        fold.quadTo(.323f, .095f, .304f, .169f);
        fold.close();
        c.drawPath(fold, paint);
        paint.setColor(0xfff4f5ee);
        c.drawRoundRect(.211f, .153f, .309f, .210f, .013f, .030f, paint);
        c.drawOval(.299f, .015f, .323f, .082f, paint);
        return artwork;
    }
}
