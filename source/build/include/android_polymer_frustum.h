#pragma once

// Five caller-owned frustum planes: left/right/top/bottom/far.
// No normalization or near plane; preserve Polymer's existing rules.
// Matrices are GL column-major arrays of 16 floats; output has 20 floats.
#ifdef __cplusplus
extern "C" {
#endif
void EDukeExtractPolymerFrustum(const float *modelview, const float *projection, float *frustum);
#ifdef __cplusplus
}
#endif
