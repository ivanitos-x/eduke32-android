#pragma once
#include <stdint.h>

// All arrays have capacity entries. The caller owns both ping-pong buffers.
// next links may describe multiple contours and are consumed by each pass.
struct AndroidMapContour
{
    int32_t *x, *y, *next;
};

struct AndroidMapClip
{
    AndroidMapContour points, scratch;
    int16_t *splits;
    int32_t capacity;
    int32_t left, top, right, bottom; // inclusive window, integer pixels
};

extern "C" int32_t AndroidMap_clipPolygon(AndroidMapClip const *clip, int32_t count, int32_t flags);
