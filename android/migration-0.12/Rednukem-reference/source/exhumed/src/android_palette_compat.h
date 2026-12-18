#pragma once

#include "palette.h"

static inline void ExhumedTint(int r, int g, int b)
{
    // The shared renderer exposes a blended fade rather than additive RGB tint.
    int const strength = min(255, max(abs(r), max(abs(g), abs(b))));
    videoFadePalette(clamp(r, 0, 255), clamp(g, 0, 255), clamp(b, 0, 255), strength);
}