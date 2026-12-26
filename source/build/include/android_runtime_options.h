#pragma once
#include <stdint.h>

bool AndroidInteractiveEnabled();
bool AndroidShowUseEnabled();
bool AndroidBloodLightsEnabled();
void AndroidSetInteractive(bool enabled);
void AndroidSetShowUse(bool enabled);
void AndroidSetBloodLights(bool enabled);
bool AndroidTakeWorldTap(float *x, float *y);
bool AndroidTakeWorldTap(float *x, float *y, float *capX, float *capY);

// One copy in libeduke_menu. The engine owns playback and refreshes on its game thread.
bool AndroidMusicMp3Enabled();
void AndroidSetMusicMp3(bool enabled);
void AndroidRefreshMusic();
inline void AndroidApplyMusicMp3(bool enabled)
{
    if (AndroidMusicMp3Enabled() == enabled) return;
    AndroidSetMusicMp3(enabled);
    AndroidRefreshMusic();
}

#if DIAGNOSTICS
bool AndroidDiagnosticsEnabled();
void AndroidSetDiagnostics(bool enabled);
void AndroidReportDisplay(const char *gpu, int renderer, int width, int height, int fps, int hz);
// Render/game-thread-only diagnostic snapshot; pixel data is copied synchronously.
void AndroidReportTileInspector(const char *line, const char *caption, int width, int height, const uint32_t *argb);
#else
inline bool AndroidDiagnosticsEnabled() { return false; }
#endif
