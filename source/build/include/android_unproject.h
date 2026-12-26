#pragma once

// Pure matrix math; caller owns all arrays and output pointers.
// The historical return value, failure behavior, and output ordering are unchanged.
extern "C" int AndroidMath_unproject(const float *win, const float *modelMatrix,
    const float *projMatrix, const int *viewport, float *objx, float *objy, float *objz);
