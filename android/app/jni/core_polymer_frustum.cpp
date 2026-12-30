// Derived exactly from Build Polymer CPU frustum math (polymer.cpp).
// See BUILDLIC.TXT. The renderer retains all GL and logging state.
#include "android_polymer_frustum.h"
#include <stdint.h>

extern "C" void EDukeExtractPolymerFrustum(const float *modelview, const float *projection,
                                         float *frustum)
{
    float matrix[16];
    // Preserve operation order, FMA policy of the build, and the full
    // temporary matrix so aliased output cannot affect matrix inputs.
    for (int col = 0; col < 4; ++col)
        for (int row = 0; row < 4; ++row)
            matrix[col * 4 + row] = projection[row] * modelview[col * 4]
                + projection[4 + row] * modelview[col * 4 + 1]
                + projection[8 + row] * modelview[col * 4 + 2]
                + projection[12 + row] * modelview[col * 4 + 3];

    int32_t i = 0;
    do
    {
        uint32_t ii = i<<2, iii = (i<<2) + 3;
        frustum[i] = matrix[iii] + matrix[ii];
        frustum[i + 4] = matrix[iii] - matrix[ii];
        frustum[i + 8] = matrix[iii] - matrix[ii + 1];
        frustum[i + 12] = matrix[iii] + matrix[ii + 1];
        frustum[i + 16] = matrix[iii] - matrix[ii + 2];
    }
    while (++i < 4);
}
