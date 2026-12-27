#include "android_md3_bounds.h"
#include <math.h>
#include <string.h>

extern "C" void AndroidMD3FrameBounds(const void *model, int32_t frame, int32_t surfaces,
                                      AndroidMD3Surface surface, AndroidMD3Bounds *out)
{
    AndroidMD3Bounds b{};
    for (int pass = 0; pass < 2; ++pass)
    {
        for (int32_t s = 0; s < surfaces; ++s)
        {
            int32_t count;
            const auto *p = static_cast<const unsigned char *>(surface(model, frame, s, &count));
            for (int32_t n = 0; n < count; ++n, p += 8)
            {
                int16_t xyz[3];
                memcpy(xyz, p, sizeof(xyz));
                if (!pass)
                {
                    for (int axis = 0; axis < 3; ++axis)
                    {
                        // Preserve legacy bounds when the first surface is empty.
                        if ((!s && !n) || b.lo[axis] > xyz[axis]) b.lo[axis] = xyz[axis];
                        if ((!s && !n) || b.hi[axis] < xyz[axis]) b.hi[axis] = xyz[axis];
                    }
                }
                else
                {
                    const float x = xyz[0] - b.center[0], y = xyz[1] - b.center[1], z = xyz[2] - b.center[2];
                    const float dist = x*x + y*y + z*z;
                    if (dist > b.radius) b.radius = dist;
                }
            }
        }
        if (!pass) for (int a = 0; a < 3; ++a) b.center[a] = (b.lo[a] + b.hi[a]) * .5f;
    }
    b.radius = sqrtf(b.radius);
    *out = b;
}
