#ifndef DIAGNOSTICS
#define DIAGNOSTICS 0
#endif
#include "android_menu_runtime.h"
#include "android_runtime_options.h"
#include <algorithm>
#include <cassert>

static int refreshes;
static bool enabled = true;
bool AndroidMusicMp3Enabled() { return enabled; }
void AndroidSetMusicMp3(bool on) { enabled = on; }
void AndroidRefreshMusic() { ++refreshes; }

int main()
{
    int n = 0;
    auto rows = AndroidMenuItems(AndroidMenuScreen::GameSetup, &n);
    assert(n == 7 + DIAGNOSTICS);
    assert(rows[5] == AndroidMenuItem::Interactive && rows[6] == AndroidMenuItem::ShowUse);
    assert(std::count(rows, rows + n, AndroidMenuItem::Diagnostics) == DIAGNOSTICS);
    rows = AndroidMenuItems(AndroidMenuScreen::Video, &n);
    assert(std::count(rows, rows + n, AndroidMenuItem::PolymerSetup) == 1);
#if !DIAGNOSTICS
    assert(!AndroidDiagnosticsEnabled());
#endif
    AndroidApplyMusicMp3(true);
    assert(enabled && refreshes == 0);
    AndroidApplyMusicMp3(false);
    AndroidApplyMusicMp3(false);
    assert(!enabled && refreshes == 1);
    AndroidApplyMusicMp3(true);
    assert(enabled && refreshes == 2);
}
