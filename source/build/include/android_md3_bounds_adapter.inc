// Included only by Android MD3 loaders, after their own model declarations.
#include "android_md3_bounds.h"
#include <stddef.h>
static_assert(sizeof(md3xyzn_t) == 8 && offsetof(md3xyzn_t,x) == 0 &&
              offsetof(md3xyzn_t,y) == 2 && offsetof(md3xyzn_t,z) == 4, "unexpected MD3 vertex layout");

static void md3postload_common(md3model_t *model)
{
    for (int32_t f = 0; f < model->head.numframes; ++f)
    {
        AndroidMD3Bounds b;
        AndroidMD3FrameBounds(model, f, model->head.numsurfs,
            [](const void *m, int32_t fr, int32_t s, int32_t *count) -> const void *
            {
                const auto &surf = static_cast<const md3model_t *>(m)->head.surfs[s];
                *count = surf.numverts;
                return *count > 0 ? surf.xyzn + size_t(fr) * size_t(*count) : nullptr;
            }, &b);
        auto &dst = model->head.frames[f];
        dst.min = {b.lo[0], b.lo[1], b.lo[2]};
        dst.max = {b.hi[0], b.hi[1], b.hi[2]};
        dst.cen = {b.center[0], b.center[1], b.center[2]};
        dst.r = b.radius;
    }
}
