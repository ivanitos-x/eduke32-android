// Derived from Build engine.cpp dorotspr_handle_bit2. See BUILDLIC.TXT.
#include "android_sprite_layout.h"

namespace
{
// Preserve scale's truncation toward zero and mulscale16's arithmetic shift.
// Use unsigned intermediates for the original 32-bit coordinate wraparound.
int32_t scale(int32_t a, int32_t b, int32_t d) { return int32_t(int64_t(a) * b / d); }
int32_t mul16(int32_t a, int32_t b) { return int32_t((int64_t(a) * b) >> 16); }
}

void AndroidSprite_layout(AndroidSpriteView const *view, int32_t *sx, int32_t *sy, int32_t *zoom,
                          int32_t flags, int32_t xSum, int32_t ySum, int32_t *yx, int32_t *xy)
{
    if (!view || !yx || !xy) return;
    int32_t width = view->width, height = view->height;
    bool const wide = !(flags & SpriteStretch) && 4LL * height <= 3LL * width;
    int32_t const yAspect = wide ? (12 << 16) / 10 : view->yxAspect;
    int32_t const xAspect = wide ? (10 << 16) / 12 : view->xyAspect;
    if (!(flags & SpriteAuto))
    {
        *yx = yAspect;
        *xy = xAspect;
        return;
    }
    if (!sx || !sy || !zoom || width <= 0 || height <= 0 || !view->spriteAspect) return;

    uint32_t x = *sx, y = uint32_t(*sy) + view->yOffset;
    int32_t const align = flags & SpriteAlignMask;
    if (wide)
    {
        if (align && align != SpriteAlignMask)
        {
            uint32_t const delta = uint32_t(scale(120 << 16, width, height)) - (160u << 16);
            x += (align & SpriteAlignRight) ? delta : 0u - delta;
        }
        if (align == SpriteAlignMask) height = scale(width, 3, 4);
        else width = scale(height, 4, 3);
    }

    int32_t const yxScale = mul16(yAspect, view->spriteAspect);
    int32_t const xyScale = scale(xAspect, 65536, view->spriteAspect);
    int32_t const dx = int32_t(x - (320u << 15)), dy = int32_t(y - (200u << 15));
    int32_t factor;
    if (!(flags & SpriteNoClip))
    {
        int32_t const adjusted = scale(view->viewportWidth, width, view->width);
        x = ((uint32_t(xSum) + 2) << 15) + scale(dx, adjusted, 320);
        factor = mul16(view->viewportScale, view->spriteAspect);
        if (align == SpriteAlignMask) factor = scale(factor, height, view->height);
        y = ((uint32_t(ySum) + 2) << 15) + mul16(dy, factor);
    }
    else
    {
        x = (uint32_t(width) << 15) + 32768u + scale(dx, width, 320);
        factor = scale(width, yxScale, 320);
        y = (uint32_t(height) << 15) + 32768u + mul16(dy, factor);
        if (align == SpriteAlignMask) y += (uint32_t(view->height) - height) << 15;
        else x += (uint32_t(view->width) - width) << 15;
        if (flags & SpriteCenterOrigin) x += uint32_t(view->width) << 15;
    }
    *sx = int32_t(x);
    *sy = int32_t(y);
    *zoom = mul16(*zoom, factor);
    *yx = yxScale;
    *xy = xyScale;
}
