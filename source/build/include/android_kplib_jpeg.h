// Original KPLIB JPEG IDCT by Ken Silverman; caller owns 64 coefficients.
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
void AndroidKpJpegIDCT(int32_t *coefficients, uint8_t rowFlags);
#ifdef __cplusplus
}
#endif
