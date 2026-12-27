#pragma once
#include <stdint.h>

// Snapshot for a single draw. Dimensions are pixels, scales and offsets 16.16.
struct AndroidSpriteView
{
    int32_t width, height, viewportWidth, viewportScale;
    int32_t yxAspect, xyAspect, yOffset, spriteAspect;
};

enum AndroidSpriteFlags
{
    SpriteAuto = 2, SpriteNoClip = 8, SpriteAlignLeft = 256, SpriteAlignRight = 512,
    SpriteAlignMask = SpriteAlignLeft | SpriteAlignRight, SpriteStretch = 1024,
    SpriteCenterOrigin = 1 << 30
};

extern "C" void AndroidSprite_layout(AndroidSpriteView const *view, int32_t *sx, int32_t *sy,
    int32_t *zoom, int32_t flags, int32_t xSum, int32_t ySum, int32_t *yx, int32_t *xy);
