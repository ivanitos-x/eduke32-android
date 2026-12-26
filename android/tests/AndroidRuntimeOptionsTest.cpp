#ifndef DIAGNOSTICS
#define DIAGNOSTICS 0
#endif
#include "android_menu_runtime.h"
#include "android_runtime_options.h"
#include <algorithm>
#include <cassert>

static int availableRates;
int AndroidMenuFrameRates(int *rates, int capacity)
{
    assert(capacity == 16);
    int const count = std::min(availableRates, capacity);
    for (int i = 0; i < count; ++i) rates[i] = 60 + i * 5;
    return count;
}

static int refreshes;
static bool enabled = true;
bool AndroidMusicMp3Enabled() { return enabled; }
void AndroidSetMusicMp3(bool on) { enabled = on; }
void AndroidRefreshMusic() { ++refreshes; }

int main()
{
    AndroidMenuFrameLimits limits;
    for (int count : {1, 2, 16, 20, 1})
    {
        availableRates = count;
        limits.read();
        assert(limits.rateCount == std::min(16, count));
        for (int i = 0; i < limits.rateCount; ++i)
            assert(limits.indexOf(60 + i * 5) == i);
        assert(limits.indexOf(-2) == limits.rateCount);
        assert(limits.indexOf(-1) == -1 && limits.indexOf(0) == -1);
        assert(limits.indexOf(60 + 5 * limits.rateCount) == -1);
    }
    int n = 0;
    auto rows = AndroidMenuItems(AndroidMenuScreen::GameSetup, &n);
    assert(n == 7 + DIAGNOSTICS);
    assert(rows[5] == AndroidMenuItem::Interactive && rows[6] == AndroidMenuItem::ShowUse);
    assert(std::count(rows, rows + n, AndroidMenuItem::Diagnostics) == DIAGNOSTICS);
    rows = AndroidMenuItems(AndroidMenuScreen::Video, &n);
    assert(std::count(rows, rows + n, AndroidMenuItem::PolymerSetup) == 1);
    assert(std::count(rows, rows + n, AndroidMenuItem::FrameLimit) == 1);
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
