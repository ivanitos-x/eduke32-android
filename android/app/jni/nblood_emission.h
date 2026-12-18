#pragma once
#include <initializer_list>

// Native Blood art IDs. Fullbright is independent of a world light.
// Ranges are in Build units. Small decorative lights use a shorter reach
// than the 1024-unit BloodCM flare. Never treat switch/trap art as a lamp.
struct BloodEmission
{
    bool bright;
    int range;
    int color;
    bool atTop;
};

static inline BloodEmission bloodEmission(int stat, int type, int tile, bool enabled)
{
    constexpr int flame = 144 | (64 << 8) | (24 << 16);
    if (stat == kStatDecoration)
    {
        if (!enabled) return {};
        if (type == kDecorationTorch) return {true, 640, flame, true};
        if (type == kDecorationCandle) return {true, 320, flame, true};
        if (type != 0) return {};
        switch (tile)
        {
            case 560: case 564: // LAMP03 and TORCH02, untyped original art
            case 580: case 584: // LIGHTER1/2
                return {true, 640, flame, true};
            case 938: return {true, 320, flame, true}; // LIGHT4
            case 601: case 1701: return {true, 0, 0, false}; // skull, vase
            case 2101: case 3566: case 3533: return {true, 768, flame, false};
        }
    }
    if (stat == kStatFX || stat == kStatExplosion || stat == kStatProjectile || stat == kStatDecoration)
    {
        switch (tile)
        {
            case 2083: case 2090: case 2123: case 2130: case 2135:
            case 2175: case 2176: case 2262: case 2263: case 2280: case 2296:
            case 2406: case 2424: case 2427: case 3056: case 3135: case 3511:
            case 3532: case 3539: case 3580: case 984: case 2378: case 3479:
            case 2101: case 3566: case 3533:
                return {true, 0, 0, false};
        }
    }
    return {};
}

// BloodCM E1M1 torch 5690 has visible SE50s 64..255 units away.
// Favor a long unobstructed direction, then the original facing.
struct BloodTorchSpot { int angle, offset, range; };
template<class Visible>
static constexpr BloodTorchSpot bloodTorchSpot(int type, int tile, int facing, Visible visible)
{
    if (type != kDecorationTorch && !(type == 0 && (tile == 560 || tile == 564)))
        return {};
    for (int offset = 256; offset >= 64; offset /= 2)
        for (int delta : {0, 256, -256, 512, -512, 768, -768, 1024})
        {
            int angle = (facing + delta) & 2047;
            if (visible(angle, offset))
                return {angle, offset, offset == 256 ? 7000 : offset == 128 ? 5000 : 4000};
        }
    return {};
}
