package com.codex.eduke32;

import java.nio.ByteBuffer;
import java.util.concurrent.Callable;
import java.util.function.Predicate;

/** Runs codec and file operations off the game thread, with one reusable frame slot. */
final class DemoExportWorker {
    static final int PREPARING = -1, FAILED = -2, CANCELLED = -3, SAVED = Integer.MAX_VALUE;
    private volatile int progress = PREPARING;
    private volatile boolean abort;
    private boolean busy;
    private boolean finish;
    private ByteBuffer pixels, pcm;
    private int width, height;
    private boolean audio;

    DemoExportWorker(Callable<DemoVideoExport> factory, Predicate<DemoVideoExport> publish) {
        new Thread(() -> run(factory, publish), "Duke demo encoder").start();
    }

    synchronized boolean acceptsFrame() {
        return progress >= 0 && !done() && !busy && !finish && !abort;
    }

    synchronized boolean offer(ByteBuffer rgba, int w, int h, ByteBuffer samples) {
        if (!acceptsFrame()) return false;
        pixels = copy(rgba, pixels);
        audio = samples != null;
        if (audio) pcm = copy(samples, pcm);
        width = w;
        height = h;
        busy = true;
        notifyAll();
        return true;
    }

    private static ByteBuffer copy(ByteBuffer from, ByteBuffer into) {
        if (into == null || into.capacity() < from.remaining())
            into = ByteBuffer.allocateDirect(from.remaining());
        into.clear();
        into.put(from).flip();
        return into;
    }

    synchronized void end(boolean commit) {
        if (done()) return;
        if (commit) finish = true;
        else abort = true;
        notifyAll();
    }

    int progress() { return progress; }
    boolean cancelled() { return abort; }
    boolean done() { return progress == SAVED || progress <= FAILED; }

    private void run(Callable<DemoVideoExport> factory, Predicate<DemoVideoExport> publish) {
        int result = FAILED;
        String stage = "codec startup";
        int submitted = 0;
        try (DemoVideoExport encoder = factory.call()) {
            progress = 0;
            stage = "waiting for first frame";
            while (true) {
                synchronized (this) {
                    while (!busy && !finish && !abort) wait();
                    if (abort || !busy) break;
                }
                stage = "encode frame";
                encoder.write(pixels, width, height, audio ? pcm : null);
                submitted++;
                synchronized (this) {
                    progress = encoder.encodedFrames();
                    busy = false;
                }
            }
            stage = "verify and publish";
            if (!abort && publish.test(encoder)) result = SAVED;
            else if (abort) result = CANCELLED;
        } catch (Exception failure) {
            android.util.Log.e("DemoExport", "Background export failed: " + stage
                    + ", submitted=" + submitted + ", encoded=" + Math.max(progress, 0), failure);
        } finally {
            if (org.libsdl.app.BuildConfig.DIAGNOSTICS)
                android.util.Log.i("DemoExport", "Worker end: stage=" + stage + ", submitted=" + submitted
                        + ", encoded=" + Math.max(progress, 0) + ", cancelled=" + abort + ", published=" + (result == SAVED));
            progress = result;
        }
    }
}
