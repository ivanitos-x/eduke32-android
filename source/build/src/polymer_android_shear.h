#pragma once
#include <cmath>

// Eye space looks down -Z. Preserve the old pitch's projected horizon
// (tan(pitch) = -(horizon - 100) / 128) without rotating vertical edges.
// Column-major. Roll acts on the offset as well as on the camera.
static inline void androidPolymerShear(float horizon, float rollRadians, float (&m)[16])
{
    const float slope = (horizon - 100.f) / 128.f;
    for (int i = 0; i < 16; ++i) m[i] = (i % 5 == 0) ? 1.f : 0.f;
    m[8] = slope * std::sin(rollRadians);
    m[9] = slope * std::cos(rollRadians);
}
