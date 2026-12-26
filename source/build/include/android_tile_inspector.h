#pragma once
#include <stdint.h>

#if defined(__ANDROID__) && DIAGNOSTICS
// Common renderer-owned inspector state. Game adapters only identify the
// primary interpolated view and their own non-drawable marker sprites.
namespace AndroidTileInspector {
using VisibleSprite = bool (*)(int);
void clear();
void sample(unsigned now, int self, int32_t x, int32_t y, int32_t z, int sect,
            int angle, float horizon, float centerHorizon, VisibleSprite visibleSprite);
void endFrame();
}
#endif
