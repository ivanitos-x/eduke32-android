#pragma once
#include <stdint.h>

// Engine adapters own the frame/surface structs; the only wire layout read
// here is one MD3 vertex: three native-endian int16 coordinates + two bytes.
struct AndroidMD3Bounds { float lo[3], hi[3], center[3], radius; };
typedef const void *(*AndroidMD3Surface)(const void *, int32_t, int32_t, int32_t *);
extern "C" void AndroidMD3FrameBounds(const void *model, int32_t frame, int32_t surfaces,
                                      AndroidMD3Surface surface, AndroidMD3Bounds *out);
