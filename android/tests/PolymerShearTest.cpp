#include "../../source/build/src/polymer_android_shear.h"
#include "android_menu_runtime.h"
#include <algorithm>
#include <cassert>

int main()
{
    float m[16];
    for (float horizon : {-28.f, 68.f, 100.f, 132.f, 228.f})
    {
        androidPolymerShear(horizon, 0.f, m);
        for (int i = 0; i < 16; ++i)
            if (i != 9) assert(m[i] == (i % 5 == 0 ? 1.f : 0.f));
        float const pitch = -std::atan2(horizon - 100.f, 128.f);
        for (float z : {-1.f, -10.f, -500.f})
            assert(std::abs((m[9] * z) / -z - std::tan(pitch)) < 1e-5f);
        androidPolymerShear(horizon, std::acos(-1.f) / 2.f, m);
        assert(std::abs(m[9]) < 1e-5f && std::abs(m[8] + std::tan(pitch)) < 1e-5f);
    }
    int count = 0;
    auto items = AndroidMenuItems(AndroidMenuScreen::Options, &count);
    assert(std::count(items, items + count, AndroidMenuItem::Cheats) == 1);
    items = AndroidMenuItems(AndroidMenuScreen::Video, &count);
    assert(std::count(items, items + count, AndroidMenuItem::YShearing) == 1);
}
