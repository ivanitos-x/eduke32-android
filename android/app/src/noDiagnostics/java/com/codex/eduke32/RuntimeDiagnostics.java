package com.codex.eduke32;

// Compile-only bridge. BuildConfig.DIAGNOSTICS strips creation and update calls.
final class RuntimeDiagnostics {
    RuntimeDiagnostics(GameActivity a, android.view.ViewGroup root, android.view.SurfaceView surface,
                       android.view.View controls, android.os.Handler handler) {}
    void update(String gpu, int renderer, int width, int height, int fps, int hz) {}
    void created() {}
    void traceSurface(String phase) {}
    void verifyLater() {}
    void close() {}
}
