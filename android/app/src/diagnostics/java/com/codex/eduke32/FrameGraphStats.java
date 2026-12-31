package com.codex.eduke32;

// Debug-only view model, independent of Android drawing and JNI ownership.
final class FrameGraphStats {
    static final int CAPACITY = 128, HEADER = 2, STRIDE = 3;
    static final int BUFFER_SIZE = HEADER + STRIDE * CAPACITY;
    int count, latest, maximum, cpu = -1, swap, scale = 33333;
    double fps;

    void clear() {
        count = latest = maximum = swap = 0;
        cpu = -1;
        fps = 0;
        scale = 33333;
    }

    boolean update(int[] history, int n) {
        clear();
        if (history == null || n <= 0 || n > CAPACITY || history.length < HEADER + n * STRIDE
                || history[1] != n) return false;
        long total = 0;
        for (int i = 0; i < n; ++i) {
            int pos = HEADER + i * STRIDE;
            int frame = history[pos], thread = history[pos+1], submit = history[pos+2];
            if (frame <= 0 || thread < -1 || submit < 0 || submit > frame) {
                clear();
                return false;
            }
            total += frame;
            maximum = Math.max(maximum, frame);
            scale = Math.max(scale, Math.max(frame, thread));
        }
        int pos = HEADER + (n-1) * STRIDE;
        count = n;
        latest = history[pos];
        cpu = history[pos+1];
        swap = history[pos+2];
        fps = n * 1_000_000.0 / total;
        return true;
    }
}
